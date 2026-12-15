#pragma once

#include <deque>

namespace MmoScreen
{
	/**
	 * 확인 창의 대기열(엔진 없는 코드). 확인 창은 하나라서, 떠 있는 동안 온 물음(파티 초대)은 뒤에 서고 앞의 것에 답한 뒤에 보인다.
	 * 번호만 다루고, 물음의 내용은 뷰모델(UMmoConfirmViewModel)이 번호로 가진다.
	 */
	class FPopupQueue
	{
	public:
		/** 뒤에 세우고 그 번호(1부터. 다시 쓰지 않음)를 준다. */
		int Push()
		{
			Ids.push_back(++Last);
			return Last;
		}

		/** 지금 보일 것의 번호. 없으면 0. */
		int Front() const { return Ids.empty() ? 0 : Ids.front(); }

		/** 맨 앞을 뺀다(답했거나 닫음). */
		void Pop()
		{
			if (!Ids.empty())
			{
				Ids.pop_front();
			}
		}

		/** 그 번호를 어디에 서 있든 뺀다(만료된 초대). 없으면 하는 일이 없다. */
		void Remove(int Id) { std::erase(Ids, Id); }

		void Clear() { Ids.clear(); }

	private:
		std::deque<int> Ids;
		int Last = 0;
	};
}
