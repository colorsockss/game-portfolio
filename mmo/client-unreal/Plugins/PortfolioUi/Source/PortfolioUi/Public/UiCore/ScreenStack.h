#pragma once
// UE 타입 없이 표준 C++만 쓴다. 어떤 화면이 열려 있고, 뒤로 가기가 무엇을 닫고, 입력을 어디로 보낼지를 정한다.
// 게임을 모른다: 화면은 번호(FScreenId)이고 화면마다의 규칙은 게임이 준 함수로 읽는다. 위젯을 만들고 붙이는 일은 화면 관리자가 이 판단을 따라 한다.
// Unity 클라이언트가 같은 구조를 C#으로 옮긴다.
// PORTFOLIOUI_API는 UE가 모듈 밖으로 내보내는 표시이고, 엔진 없는 빌드(Tests/run.mjs)에서는 빈 매크로다.

#include <cstdint>
#include <optional>
#include <type_traits>
#include <vector>

namespace UiCore
{
	/** 화면의 번호. 게임이 자기 열거형으로 정하고(열거형의 값이 곧 번호), 여기서는 번호로만 다룬다. 열거형을 그대로 넘길 수 있다. */
	struct FScreenId
	{
		uint8_t Value = 0;

		constexpr FScreenId() = default;
		constexpr explicit FScreenId(uint8_t InValue) : Value(InValue) {}

		template <typename TEnum, typename = std::enable_if_t<std::is_enum_v<TEnum>>>
		constexpr FScreenId(TEnum Screen) : Value(static_cast<uint8_t>(Screen)) {}

		/** 게임의 열거형으로 되돌린다. */
		template <typename TEnum>
		constexpr TEnum As() const { return static_cast<TEnum>(Value); }

		friend constexpr bool operator==(FScreenId A, FScreenId B) { return A.Value == B.Value; }
		friend constexpr bool operator!=(FScreenId A, FScreenId B) { return A.Value != B.Value; }
	};

	/** 화면이 올라가는 층. 아래에서 위로 그린다. */
	enum class ELayer : uint8_t
	{
		Hud,
		Window,
		Popup,
	};

	/** 열린 화면들이 정하는 입력. */
	enum class EInputMode : uint8_t
	{
		/** 화면만 입력을 받는다. */
		Ui,
		/** 게임이 입력을 받는다. */
		Game,
		/** 창이 열려 있다: 화면과 게임이 함께 받는다. 이 동안 게임이 무엇을 막을지는 게임이 정한다. */
		Window,
	};

	/** 화면 하나의 규칙. 게임의 화면 표가 화면마다 하나씩 가진다. */
	struct FScreenRule
	{
		ELayer Layer;
		/** 뒤로 가기(Esc, Android 뒤로 버튼)로 닫히는가. */
		bool bBackCloses;
		EInputMode Mode;
		/** 화면의 위젯 에셋(패키지 경로). 화면 관리자가 여기서 불러온다. */
		const char* Asset;
	};

	/** 화면의 규칙을 주는 함수(게임의 화면 표). */
	using FRuleOf = const FScreenRule& (*)(FScreenId);

	/** 열린 화면들과 연 차례. */
	class PORTFOLIOUI_API FScreenStack
	{
	public:
		FScreenStack() = default;
		explicit FScreenStack(FRuleOf InRules) : Rules(InRules) {}

		/** 연다. 이미 열려 있으면 그 층의 맨 위로 올린다. */
		void Open(FScreenId Screen);

		/** 닫는다. 열려 있지 않으면 아무것도 하지 않는다. */
		void Close(FScreenId Screen);
		bool IsOpen(FScreenId Screen) const;

		/** 뒤로 가기가 닫을 화면: 뒤로 닫히는 화면 중 가장 위 층(팝업 → 창)에서 마지막으로 연 것. 없으면 비어 있다. */
		std::optional<FScreenId> BackTarget() const;

		/** 하나라도 Ui면 Ui, 아니면 하나라도 Window면 Window, 아니면 Game. */
		EInputMode InputMode() const;

		/** 열린 차례(먼저 연 것이 앞). */
		const std::vector<FScreenId>& Opened() const { return Order; }

		const FScreenRule& RuleOf(FScreenId Screen) const { return Rules(Screen); }

	private:
		FRuleOf Rules = nullptr;
		std::vector<FScreenId> Order;
	};
}
