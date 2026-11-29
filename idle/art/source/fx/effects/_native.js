import { Painter } from "../../core/index.js";

// 도형은 원래 좌표계에서 움직이고, Painter는 최종 격자의 픽셀 중심에서 도형을 평가한다.
// 선과 점도 최종 격자에 직접 그리므로 한 픽셀짜리 윤곽이나 불씨가 축소 중에 빠지지 않는다.
class NativePainter extends Painter {
  toX(x, y) { return super.toX(x * this.drawScale, y * this.drawScale); }
  toY(x, y) { return super.toY(x * this.drawScale, y * this.drawScale); }
  fromX(x, y) { return super.fromX(x, y) / this.drawScale; }
  fromY(x, y) { return super.fromY(x, y) / this.drawScale; }

  glow(x, y, radius, color, strength) {
    super.glow(x, y, radius * this.drawScale, color, strength);
  }

  glowLine(x0, y0, x1, y1, radius, color, strength) {
    super.glowLine(x0, y0, x1, y1, radius * this.drawScale, color, strength);
  }

  glowRing(x, y, radius, width, color, strength) {
    super.glowRing(x, y, radius * this.drawScale, width * this.drawScale, color, strength);
  }
}

// 크기·속도 옵션은 내보낼 픽셀 단위로 기록한다. 원본 효과의 도형 좌표로 돌려서 시뮬레이션한다.
const pixelOptions = ["height", "radius", "reach", "width", "size", "speed"];

export function scalePixelOptions(options, scale) {
  const scaled = { ...options };
  for (const key of pixelOptions) {
    if (typeof scaled[key] === "number") scaled[key] *= scale;
  }
  return scaled;
}

export function nativeEffect(effect, drawScale = 1) {
  if (drawScale === 1) return effect;

  const toPixels = value => Math.round(value * drawScale);
  const meta = {
    ...effect.meta,
    size: effect.meta.size.map(value => Math.ceil(value * drawScale)),
    origin: effect.meta.origin.map(toPixels),
    options: scalePixelOptions(effect.meta.options, drawScale),
  };
  const paint = (painter, method, effectOptions, time) => {
    const native = Object.assign(Object.create(NativePainter.prototype), painter, { drawScale });
    method(native, time, effectOptions);
  };
  const mod = {
    ...effect.mod,
    meta,
    create(options) {
      const restored = scalePixelOptions(options, 1 / drawScale);
      const impl = effect.mod.create ? effect.mod.create(restored) : effect.mod;
      return {
        update: impl.update && (delta => impl.update(delta, restored)),
        draw: (p, t) => paint(p, impl.draw, restored, t),
        drawBack: impl.drawBack && ((p, t) => paint(p, impl.drawBack, restored, t)),
      };
    },
  };
  return { ...effect, meta, mod };
}
