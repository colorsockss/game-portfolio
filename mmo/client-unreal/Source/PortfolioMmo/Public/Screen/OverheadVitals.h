#pragma once

#include <algorithm>
#include <cmath>

namespace MmoScreen
{
	/** 자신의 원거리 공격이 머리 위 이름표 아래쪽을 통과하는지 위젯 좌표로 판단한다. */
	struct FShotClearance
	{
		double Begin = -2.;
		double Until = -1.;

		// 같은 프레임을 두 번 그리더라도 실제 발사 시점까지 투명도를 유지한다.
		float Opacity(double Now) const
		{
			const double Blend = std::max(1. - (Now - Begin) * 6., (Now - Until) * 4.);
			return static_cast<float>(std::clamp(Blend, 0., 1.));
		}

		void Start(double Now, double Dx, double Dy, double Gap, double Width)
		{
			// 무기에서 적까지 올라가는 선이 체력 바를 만나는 지점에 깃 너비도 남긴다.
			if (Gap > 0. && Dy < -Gap && std::abs(Dx) * Gap < -Dy * (Width * .5 + 9.))
			{
				Begin = Now - (1. - Opacity(Now)) / 6.;
				Until = Now + 1.05;
			}
		}

		float Update(double Now, bool CanFade, float Hp, float Mp)
		{
			if (!CanFade || Hp <= .4f || Mp <= .2f)
			{
				*this = {};
			}
			return Opacity(Now);
		}
	};

	/** 체력의 현재 값과 직전 피격으로 잃은 부분. 이름표를 돌려쓸 때 함께 비운다. */
	struct FOverheadVitals
	{
		float Health = -1.f;
		float Mana = -1.f;
		float Trail = -1.f;
		float Hold = 0.f;
		bool bSelf = false;
		bool bTarget = false;

		void Update(float Hp, float Mp, bool Self, bool Target, float Seconds)
		{
			const float Next = std::min(1.f, Hp);
			Mana = std::min(1.f, Mp);
			bSelf = Self;
			bTarget = !Self && Target;
			if ((!Self && !Target) || Next < 0.f || Next > Health)
			{
				Trail = Next;
				Hold = 0.f;
			}
			else if (Next < Health)
			{
				// 연타 때는 남은 자국까지 모아서 표시한다. 실제 체력 끝은 바로 옮긴다.
				Trail = std::max(Health, Trail);
				Hold = .12f;
			}
			else if (Trail > Next)
			{
				const float Wait = std::min(Hold, Seconds);
				Hold -= Wait;
				Trail = std::max(Next, Trail - (Seconds - Wait) * 1.5f);
			}
			Health = Next;
		}
	};
}
