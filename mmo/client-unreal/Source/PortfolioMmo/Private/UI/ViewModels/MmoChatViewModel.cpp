#include "UI/ViewModels/MmoChatViewModel.h"

#include "Net/MmoSession.h"
#include "Protocol/MmoPackets.h"
#include "UI/MmoText.h"
#include "World/ChatLog.h"

namespace
{
	/** 줄의 종류(채널)의 이름 키. */
	const TCHAR* KindKey(MmoWorld::EChatKind Kind)
	{
		switch (Kind)
		{
		case MmoWorld::EChatKind::Nearby: return TEXT("chat.nearby");
		case MmoWorld::EChatKind::Party: return TEXT("chat.party");
		case MmoWorld::EChatKind::World: return TEXT("chat.world");
		case MmoWorld::EChatKind::Whisper: return TEXT("chat.whisper");
		default: return TEXT("chat.system");
		}
	}

	/** 채널 버튼이 도는 차례. */
	portfolio::mmo::ChatChannel NextChannel(portfolio::mmo::ChatChannel Channel)
	{
		switch (Channel)
		{
		case portfolio::mmo::CHAT_CHANNEL_NEARBY: return portfolio::mmo::CHAT_CHANNEL_PARTY;
		case portfolio::mmo::CHAT_CHANNEL_PARTY: return portfolio::mmo::CHAT_CHANNEL_WORLD;
		case portfolio::mmo::CHAT_CHANNEL_WORLD: return portfolio::mmo::CHAT_CHANNEL_WHISPER;
		default: return portfolio::mmo::CHAT_CHANNEL_NEARBY;
		}
	}

	MmoWorld::EChatKind KindOf(portfolio::mmo::ChatChannel Channel)
	{
		switch (Channel)
		{
		case portfolio::mmo::CHAT_CHANNEL_PARTY: return MmoWorld::EChatKind::Party;
		case portfolio::mmo::CHAT_CHANNEL_WORLD: return MmoWorld::EChatKind::World;
		case portfolio::mmo::CHAT_CHANNEL_WHISPER: return MmoWorld::EChatKind::Whisper;
		default: return MmoWorld::EChatKind::Nearby;
		}
	}
}

void UMmoChatViewModel::Refresh(UMmoSession& InSession)
{
	const bool bLanguage = InSession.Strings().Version() != ShownLanguage;
	ShownLanguage = InSession.Strings().Version();
	if (bLanguage || Channel != ShownChannel)
	{
		ShownChannel = Channel;
		MMO_SET_TEXT(ChannelLabel, MmoText::Get(&InSession, KindKey(KindOf(static_cast<portfolio::mmo::ChatChannel>(Channel)))));
		UE_MVVM_SET_PROPERTY_VALUE(ToVisibility, Channel == portfolio::mmo::CHAT_CHANNEL_WHISPER ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		MMO_SET_TEXT(Hint, MmoText::Get(&InSession, TEXT("chat.hint")));
		MMO_SET_TEXT(ToHint, MmoText::Get(&InSession, TEXT("chat.to")));
	}
	const MmoWorld::FChatLog& Log = InSession.Chat();
	if (Log.Revision() == ShownRevision && !bLanguage)
	{
		return;
	}
	ShownRevision = Log.Revision();
	const MmoWorld::FEntity* Self = InSession.World().SelfEntity();
	const std::string MyName = Self ? Self->Info.name() : std::string();
	Lines.Reset();
	LineKinds.Reset();
	for (const MmoWorld::FChatLine& Line : Log.Lines())
	{
		const FString Kind = MmoText::Get(&InSession, KindKey(Line.Kind)).ToString();
		const FString Body = UTF8_TO_TCHAR(Line.Text.c_str());
		// 내가 보낸 귓속말은 받는 사람을, 나머지는 보낸 사람을 앞에 둔다.
		Lines.Add(Line.Kind == MmoWorld::EChatKind::System ? MmoText::Format(&InSession, TEXT("chat.systemLine"), { Kind, Body })
			: Line.Kind == MmoWorld::EChatKind::Whisper && Line.Sender == MyName ? MmoText::Format(&InSession, TEXT("chat.whisperTo"), { Kind, UTF8_TO_TCHAR(Line.To.c_str()), Body })
			: MmoText::Format(&InSession, TEXT("chat.line"), { Kind, UTF8_TO_TCHAR(Line.Sender.c_str()), Body }));
		LineKinds.Add(static_cast<int32>(Line.Kind));
	}
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Lines);
}

void UMmoChatViewModel::CycleChannel()
{
	Channel = NextChannel(static_cast<portfolio::mmo::ChatChannel>(Channel));
}

void UMmoChatViewModel::StartWhisper()
{
	Channel = portfolio::mmo::CHAT_CHANNEL_WHISPER;
}

void UMmoChatViewModel::Send(const FString& Text, const FString& To)
{
	UMmoSession& Net = Session();
	if (const std::optional<portfolio::mmo::Packet> Packet = MmoWorld::ChatInputPacket(TCHAR_TO_UTF8(*Text), static_cast<portfolio::mmo::ChatChannel>(Channel), TCHAR_TO_UTF8(*To),
		Net.Data().Constants.chat_max_bytes()))
	{
		Net.Send(*Packet);
	}
}

FString UMmoChatViewModel::Trim(const FString& Text) const
{
	return UTF8_TO_TCHAR(MmoWorld::TrimUtf8(TCHAR_TO_UTF8(*Text), Session().Data().Constants.chat_max_bytes()).c_str());
}
