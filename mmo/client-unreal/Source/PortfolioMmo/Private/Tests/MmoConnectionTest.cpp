// 연결(UMmoConnection)을 엔진 안에서 확인하는 자동 테스트: 닫기가 수신 스레드를 기다리지 않는지.
// `UnrealEditor-Cmd … -ExecCmds="Automation RunTests Mmo; Quit"`로 돌린다(mmo/MANUAL.md의 명령 표).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Net/MmoConnection.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoConnectionCloseTest, "Mmo.Net.Close", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoConnectionCloseTest::RunTest(const FString& Parameters)
{
	UMmoConnection* Connection = NewObject<UMmoConnection>(NewObject<UGameInstance>(GEngine));
	// 답이 오지 않는 주소(TEST-NET-1)라 수신 스레드는 연결을 기다리는 중이다. 기다리던 옛 구조에서는 닫기가 확인 간격(100 ms)까지 걸렸다.
	Connection->Connect(TEXT("192.0.2.1"), 7777);
	FPlatformProcess::Sleep(0.05f);
	const double Started = FPlatformTime::Seconds();
	Connection->Close();
	// 닫자마자 다시 연결하고 닫아도(옛 스레드가 아직 도는 동안) 기다리지 않는다.
	Connection->Connect(TEXT("192.0.2.1"), 7777);
	Connection->Close();
	const double Milliseconds = (FPlatformTime::Seconds() - Started) * 1000.0;
	TestTrue(FString::Printf(TEXT("Close and reconnect do not wait for the receive thread (%.1f ms)"), Milliseconds), Milliseconds < 20.0);
	TestFalse(TEXT("A closed connection is not connected"), Connection->IsConnected());
	return true;
}

#endif
