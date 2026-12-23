import type { IconTarget } from "../binding/components.js";
import { Kind } from "../binding/refs.js";
import type { Binder } from "../binding/view.js";

/** 8×8 아트 픽셀 칸은 소형 원본을 먼저 찾고, 없으면 같은 이름의 일반 원본을 쓴다. */
export function smallIcon<VM>(get: (vm: VM) => string): Binder<VM> {
  return {
    kind: Kind.Object,
    bind(_scope, target, vm) {
      const icon = target as IconTarget & { readonly gameObject?: { readonly activeSelf: boolean } };
      const name = get(vm);
      icon.Show(name ? `${name}_s` : "");
      if (name && !icon.gameObject?.activeSelf) icon.Show(name);
    },
  };
}
