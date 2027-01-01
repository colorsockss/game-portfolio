#include "Net/MmoConnection.h"

#include "Game/MmoDev.h"
#include <atomic>
#include <vector>

#include "Async/Async.h"
#include "Containers/Queue.h"
#include "Protocol/PacketFrames.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

DEFINE_LOG_CATEGORY(LogMmoNet);

namespace
{
	/** 수신 스레드가 멈추라는 요청을 확인하는 간격. 받을 바이트가 있으면 기다리지 않고 바로 깬다. */
	const FTimespan PollInterval = FTimespan::FromMilliseconds(100);

	/** 연결을 기다리는 최대 시간. */
	const FTimespan ConnectTimeout = FTimespan::FromSeconds(5);
}

/**
 * 연결 하나에서 수신 스레드와 게임 스레드가 함께 쓰는 것. 둘이 나눠 쥐고, 마지막으로 놓는 쪽에서 소켓을 없앤다.
 * 수신 스레드는 이름을 풀고 조회 결과를 차례로 연결해 본 뒤, 받은 바이트를 프레임으로 잘라 Packet을 큐에 넣는다. 끝날 때는 항상 Closed를 넣는다.
 */
struct FMmoLink
{
	using FInbound = UMmoConnection::FInbound;

	~FMmoLink()
	{
		ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		if (FSocket* Open = Socket.load(); Open && Sockets)
		{
			Open->Close();
			Sockets->DestroySocket(Open);
		}
	}

	/** 수신 스레드의 몸통. */
	void Run(const FString& Host, int32 Port)
	{
		Inbox.Enqueue({ FInbound::EKind::Closed, nullptr, Receive(Host, Port) });
	}

	/** 수신 스레드가 넣고 게임 스레드가 꺼낸다. */
	TQueue<FInbound, EQueueMode::Spsc> Inbox;
	/** 연결된 소켓. 수신 스레드가 Connected를 넣기 전에 한 번 쓰고, 게임 스레드는 보내기와 닫기에만 쓴다. */
	std::atomic<FSocket*> Socket = nullptr;
	/** 게임 스레드가 닫을 때 세운다. */
	std::atomic<bool> bStopping = false;

private:
	/** 연결이 끝날 때까지 받는다. 끝난 까닭을 돌려준다. */
	FString Receive(const FString& Host, int32 Port)
	{
		ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		// IPv4와 IPv6를 모두 받아 조회 결과의 차례대로 시도한다(IPv6만 되는 망에서는 DNS64가 만든 IPv6 주소, localhost는 ::1 다음 127.0.0.1).
		// OnlyUsableAddresses(AI_ADDRCONFIG): 이 기기에 그 종류의 주소가 없으면 그 종류는 받지 않는다.
		FAddressInfoResult Resolved = Sockets->GetAddressInfo(*Host, nullptr, EAddressInfoFlags::OnlyUsableAddresses, NAME_None, SOCKTYPE_Streaming);
		if (Resolved.ReturnCode != SE_NO_ERROR || Resolved.Results.IsEmpty())
		{
			return FString::Printf(TEXT("Cannot resolve %s"), *Host);
		}
		FSocket* Connected = nullptr;
		for (const FAddressInfoResultData& Result : Resolved.Results)
		{
			Result.Address->SetPort(Port);
			Connected = TryConnect(*Sockets, *Result.Address);
			if (Connected || bStopping)
			{
				break;
			}
			UE_LOG(LogMmoNet, Log, TEXT("Cannot connect to %s"), *Result.Address->ToString(true));
		}
		if (!Connected)
		{
			return bStopping ? TEXT("Closed") : FString::Printf(TEXT("Cannot connect to %s:%d"), *Host, Port);
		}
		Socket = Connected;
		Inbox.Enqueue({ FInbound::EKind::Connected, nullptr, FString() });

		MmoProtocol::FFrameReader Reader;
		uint8 Buffer[16 * 1024];
		while (!bStopping)
		{
			if (!Connected->Wait(ESocketWaitConditions::WaitForRead, PollInterval))
			{
				continue;
			}
			int32 BytesRead = 0;
			if (!Connected->Recv(Buffer, sizeof(Buffer), BytesRead))
			{
				return TEXT("Server closed the connection");
			}
			Reader.Append(Buffer, static_cast<size_t>(BytesRead));
			for (;;)
			{
				auto Packet = MakeUnique<portfolio::mmo::Packet>();
				const MmoProtocol::EReadResult Result = Reader.Read(*Packet);
				if (Result == MmoProtocol::EReadResult::NeedMore)
				{
					break;
				}
				if (Result == MmoProtocol::EReadResult::Malformed)
				{
					return TEXT("Malformed frame from server");
				}
				Inbox.Enqueue({ FInbound::EKind::Packet, MoveTemp(Packet), FString() });
			}
		}
		return TEXT("Closed");
	}

	/** 주소 하나에 연결한다. 연결되면 소켓을, 거절되거나 시간이 지나거나 멈추라고 하면 소켓을 닫고 nullptr를 낸다. */
	FSocket* TryConnect(ISocketSubsystem& Sockets, const FInternetAddr& Address)
	{
		FSocket* Opening = Sockets.CreateSocket(NAME_Stream, TEXT("MmoConnection"), Address.GetProtocolType());
		if (!Opening)
		{
			return nullptr;
		}
		// 수신 스레드가 Wait로 기다리다 멈춤 요청을 확인할 수 있게 논블로킹으로 쓴다.
		Opening->SetNonBlocking(true);
		Opening->SetNoDelay(true);
		bool bOk = Opening->Connect(Address);
		const FDateTime Deadline = FDateTime::UtcNow() + ConnectTimeout;
		// 연결이 끝나면 붙은 것은 쓸 수 있게, 거절된 것은 읽을 수 있게(macOS는 POLLIN|POLLHUP) 된다. 서버는 로그인 전에 보내지 않는다.
		while (bOk && !Opening->Wait(ESocketWaitConditions::WaitForWrite, PollInterval) && !Opening->Wait(ESocketWaitConditions::WaitForRead, FTimespan::Zero()))
		{
			bOk = !bStopping && FDateTime::UtcNow() <= Deadline;
		}
		// 상대 주소가 있어야 붙은 것이다. GetConnectionState는 Connect 뒤 5초 동안 오류가 없으면 붙었다고 해 거절을 놓친다.
		const TSharedRef<FInternetAddr> Peer = Sockets.CreateInternetAddr(Address.GetProtocolType());
		if (!bOk || bStopping || !Opening->GetPeerAddress(*Peer))
		{
			Opening->Close();
			Sockets.DestroySocket(Opening);
			return nullptr;
		}
		return Opening;
	}
};

void UMmoConnection::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UMmoConnection::Tick));
#if !UE_BUILD_SHIPPING
	double LagMs = 0.0;
	MmoDev::Value(TEXT("MmoLag="), LagMs);
	MmoDev::Value(TEXT("MmoLoss="), LossChance);
	LagSeconds = FMath::Max(0.0, LagMs) / 1000.0;
	LossChance = FMath::Clamp(LossChance, 0.0, 1.0);
	if (LagSeconds > 0.0 || LossChance > 0.0)
	{
		UE_LOG(LogMmoNet, Display, TEXT("Injecting %.0f ms lag and %.2f stalls per second into received packets"), LagSeconds * 1000.0, LossChance);
	}
#endif
}

void UMmoConnection::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Shutdown();
	Super::Deinitialize();
}

void UMmoConnection::Connect(const FString& Host, int32 Port)
{
	Shutdown();
	// 소켓은 수신 스레드가 이름을 푼 뒤 그 주소의 종류(IPv4, IPv6)로 만든다. 스레드는 링크를 쥐고 돌다가 스스로 끝난다.
	Link = MakeShared<FMmoLink>();
	Async(EAsyncExecution::Thread, [Opened = Link.ToSharedRef(), Host, Port]
	{
		Opened->Run(Host, Port);
	});
	UE_LOG(LogMmoNet, Log, TEXT("Connecting to %s:%d"), *Host, Port);
}

void UMmoConnection::Close()
{
	Shutdown();
}

void UMmoConnection::Resume()
{
	LastReceivedSeconds = FMath::Max(LastReceivedSeconds, FPlatformTime::Seconds() - portfolio::mmo::CONSTANT_IDLE_TIMEOUT_SECONDS + 1.0);
}

void UMmoConnection::Send(const portfolio::mmo::Packet& Packet)
{
	if (!bConnected)
	{
		return;
	}
	std::vector<uint8_t> Frame;
	MmoProtocol::AppendFrame(Packet, Frame);
	int32 Offset = 0;
	while (Offset < static_cast<int32>(Frame.size()))
	{
		int32 BytesSent = 0;
		// 논블로킹 소켓이라 보낼 버퍼가 가득 차도 실패한다. 패킷이 작아 서버가 오래 읽지 않을 때만 그렇게 되므로 끊는다.
		if (!Link->Socket.load()->Send(Frame.data() + Offset, static_cast<int32>(Frame.size()) - Offset, BytesSent))
		{
			CloseWithReason(TEXT("Send failed"));
			return;
		}
		Offset += BytesSent;
	}
}

void UMmoConnection::Handle(FInbound& Item, double Now)
{
	LastReceivedSeconds = Now;
	switch (Item.Kind)
	{
	case FInbound::EKind::Connected:
		bConnected = true;
		LastPingSeconds = Now;
		LatencyMeter.Reset();
		OnConnected.Broadcast();
		break;
	case FInbound::EKind::Packet:
		if (Item.Packet->has_pong())
		{
			LatencyMeter.Received(Now);
		}
		OnPacket.Broadcast(*Item.Packet);
		break;
	case FInbound::EKind::Closed:
		CloseWithReason(Item.Reason);
		break;
	}
}

bool UMmoConnection::Tick(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	// 델리게이트가 닫거나 다시 연결하면 Link가 바뀐다. 그 뒤로는 옛 연결의 큐를 읽지 않는다(새 연결의 일은 다음 틱에).
	const TSharedPtr<FMmoLink> Current = Link;
	FInbound Item;
	if (LagSeconds <= 0.0 && LossChance <= 0.0)
	{
		while (Current && Current == Link && Current->Inbox.Dequeue(Item))
		{
			Handle(Item, Now);
		}
	}
	else
	{
		// 넣는 지연: 받은 차례를 지키며 늦춰 넘긴다. 멈추는 동안 받은 것과 이미 기다리던 것은 멈춤이 끝날 때 몰아서 넘긴다.
		if (LossChance > 0.0 && Now >= NextLossCheck)
		{
			NextLossCheck = Now + 1.0;
			if (FMath::FRand() < LossChance)
			{
				StallUntil = Now + 0.5;
				for (FDelayed& Waiting : Delayed)
				{
					Waiting.At = FMath::Max(Waiting.At, StallUntil);
				}
			}
		}
		while (Current && Current->Inbox.Dequeue(Item))
		{
			LastReleaseSeconds = FMath::Max3(LastReleaseSeconds, Now + LagSeconds, StallUntil);
			Delayed.Add({ LastReleaseSeconds, MoveTemp(Item) });
		}
		// 꺼낸 뒤에 넘긴다: 델리게이트가 닫으면 Delayed가 비워진다(닫히면 그 뒤의 것은 버려짐).
		while (!Delayed.IsEmpty() && Delayed[0].At <= Now)
		{
			FInbound Next = MoveTemp(Delayed[0].Item);
			Delayed.RemoveAt(0);
			Handle(Next, Now);
		}
	}

	// 쌓인 것을 다 꺼낸 뒤에 잰다. 게임 스레드가 오래 멈췄다 돌아와도 그동안 받은 것이 있으면 살아 있는 연결이다.
	if (bConnected)
	{
		if (Now - LastReceivedSeconds > portfolio::mmo::CONSTANT_IDLE_TIMEOUT_SECONDS)
		{
			CloseWithReason(TEXT("No response from server"));
		}
		else if (Now - LastPingSeconds >= portfolio::mmo::CONSTANT_PING_INTERVAL_SECONDS)
		{
			LastPingSeconds = Now;
			portfolio::mmo::Packet Ping;
			Ping.mutable_ping();
			LatencyMeter.Sent(Now);
			Send(Ping);
		}
	}
	return true;
}

void UMmoConnection::Shutdown()
{
	if (Link)
	{
		// 스레드를 기다리지 않는다. 멈춤을 표시하고 소켓의 양쪽을 닫아(서버가 바로 앎) 받기를 기다리던 스레드를 깨운 뒤 놓는다.
		Link->bStopping = true;
		if (FSocket* Open = Link->Socket.load())
		{
			Open->Shutdown(ESocketShutdownMode::ReadWrite);
		}
		Link.Reset();
	}
	Delayed.Empty();
	LastReleaseSeconds = 0.0;
	StallUntil = 0.0;
	bConnected = false;
}

void UMmoConnection::CloseWithReason(const FString& Reason)
{
	Shutdown();
	UE_LOG(LogMmoNet, Log, TEXT("Connection closed: %s"), *Reason);
	OnClosed.Broadcast(Reason);
}
