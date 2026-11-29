import type { UpgradeEntry, UpgradeViewModel } from "../../presentation/view-models/upgrade.js";
import { button, label, list, row, tabBar, text, view } from "../binding/view.js";
import { smallIcon } from "./pixel-ui.js";

/** 강화 목록의 칸 하나(UpgradeCell). 오른쪽 버튼의 글자가 고른 배수의 비용이고, 길게 누르면 되풀이해 눌린다. */
const entryRow = row<UpgradeEntry>({
  icon: smallIcon(entry => entry.icon),
  nameText: text(entry => entry.name),
  levelText: text(entry => entry.level),
  bonusText: text(entry => entry.bonus),
  nextText: text(entry => entry.next),
  costText: text(entry => entry.cost),
  upgradeButton: button(entry => entry.upgrade(), { enabled: entry => entry.canUpgrade }),
});

// 프리팹은 Tools/UI/Build Upgrade Prefabs(Assets/Editor/UI/UpgradePrefabs.cs)가 만든다. 메인 화면 아래 탭 위의 판이다.
export const upgradeView = view<UpgradeViewModel>("UI/UpgradeScreen", {
  multipliers: tabBar(vm => vm.multipliers),
  items: list(vm => vm.entries, entryRow),
  titleLabel: label("menu.upgrade"),
  holdHintLabel: label("upgrade.holdHint"),
});
