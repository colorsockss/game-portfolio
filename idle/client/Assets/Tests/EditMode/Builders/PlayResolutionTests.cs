using System.Reflection;
using NUnit.Framework;
using UnityEditor;
using UnityEngine;
using ViewType = UnityEditor.PlayModeWindow.PlayModeViewTypes;

namespace PortfolioIdleRpg.Editor.Tests
{
    public sealed class PlayResolutionTests
    {
        /// <summary>시뮬레이터에서 Game 뷰로 바꾼 직후 두 고정 크기가 렌더 타깃에 적용되는지 확인한다.</summary>
        [Test]
        [Explicit("Changes the active editor view and uses two Idle resolution presets.")]
        public void FixedSizesApplyInEditModeAfterSwitchingFromSimulator()
        {
            if (Application.isBatchMode)
                Assert.Ignore("A graphical editor is required.");

            EditorWindow originalFocus = EditorWindow.focusedWindow;
            ViewType originalType = PlayModeWindow.GetViewType();
            EditorWindow originalView = PlayResolution.ActiveView;
            PropertyInfo selectedSize = (originalView != null) ? originalView.GetType().GetProperty("selectedSizeIndex") : null;
            int originalIndex = selectedSize != null ? (int)selectedSize.GetValue(originalView) : 0;
            try
            {
                Vector2Int simulated = PlayResolution.UseSimulator();
                Assert.That(simulated.x, Is.Positive);
                Assert.That(simulated.y, Is.Positive);
                Assert.That(PlayModeWindow.GetViewType(), Is.EqualTo(ViewType.SimulatorView));
                Assert.That(PlayResolution.GetActiveSize(), Is.EqualTo(simulated));

                AssertFixedSize(new Vector2Int(720, 1280));
                AssertFixedSize(new Vector2Int(1170, 2532));
            }
            finally
            {
                if (originalType == ViewType.SimulatorView)
                    PlayResolution.UseSimulator();
                else if ((selectedSize != null) && (PlayModeWindow.GetViewType() == ViewType.GameView))
                {
                    EditorWindow game = PlayResolution.ActiveView;
                    game.GetType().GetMethod("SizeSelectionCallback").Invoke(game, new object[] { originalIndex, null });
                }
                if (originalFocus != null)
                    originalFocus.Focus();
            }
        }

        /// <summary>요청한 값과 현재 Game 뷰가 Unity에 전달한 렌더링 크기를 비교한다.</summary>
        private static void AssertFixedSize(Vector2Int expected)
        {
            Assert.That(PlayResolution.Set(expected.x, expected.y), Is.EqualTo(expected));
            Assert.That(PlayModeWindow.GetViewType(), Is.EqualTo(ViewType.GameView));
            Assert.That(PlayResolution.GetActiveSize(), Is.EqualTo(expected));
            PlayModeWindow.GetRenderingResolution(out uint width, out uint height);
            Assert.That(new Vector2Int((int)width, (int)height), Is.EqualTo(expected));
        }
    }
}
