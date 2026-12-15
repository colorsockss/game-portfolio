#pragma once

#include "Screen/ScreenStack.h"

namespace MmoScreen
{
	/** 화면 전환이 이어지면 그림은 유지하고 새 목적지의 준비 상태만 다시 확인한다. */
	class FScreenTransition
	{
	public:
		void Begin(EScreen Screen)
		{
			Destination = Screen;
			bHasList = false;
			ReadyFrames = 0;
			Started = 0.;
			Fading = 0.;
		}

		void ReceivedList() { bHasList = true; }
		void End() { Destination.reset(); }
		bool Active() const { return Destination.has_value(); }
		EScreen Target() const { return *Destination; }
		bool To(EScreen Screen) const { return Destination == Screen; }

		/** 화면이 두 프레임 연속 준비되어야 전환을 마친다. 긴 프레임 하나로 페이드가 생략되지 않게 한다. */
		double Advance(double Seconds, bool bScreenReady, bool bFieldReady)
		{
			if (!Active())
			{
				return 0.;
			}
			Started += Seconds;
			if (Started >= 12.)
			{
				// 응답 또는 에셋이 누락되어도 사용자의 입력을 계속 가두지 않는다.
				End();
				return 0.;
			}
			if (!bScreenReady || (To(EScreen::CharacterSelect) && !bHasList) || (To(EScreen::Hud) && !bFieldReady))
			{
				ReadyFrames = 0;
				Fading = 0.;
				return 1.;
			}
			if (++ReadyFrames < 2 || Started < .32)
			{
				return 1.;
			}
			Fading += Seconds < .05 ? Seconds : .05;
			if (Fading >= .18)
			{
				End();
				return 0.;
			}
			return 1. - Fading / .18;
		}

	private:
		std::optional<EScreen> Destination;
		bool bHasList = false;
		int ReadyFrames = 0;
		double Started = 0.;
		double Fading = 0.;
	};
}
