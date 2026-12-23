using System;
using System.Reflection;
using UnityEditor;
using UnityEngine;
using ViewType = UnityEditor.PlayModeWindow.PlayModeViewTypes;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>플레이 뷰를 고정 해상도의 Game 뷰나 기기 시뮬레이터로 바꾼다.</summary>
    public static class PlayResolution
    {
        private const string Menu = "Tools/Debug/Play Resolution/";
        private const BindingFlags Instance = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance;
        private const BindingFlags Static = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Static;

        private static readonly Type s_playModeView = EditorType("PlayModeView");
        private static readonly Type s_gameView = EditorType("GameView");
        private static readonly Type s_simulatorView =
            Type.GetType("UnityEditor.DeviceSimulation.SimulatorWindow, UnityEditor.DeviceSimulatorModule",
                throwOnError: true);
        private static readonly Type s_hostView = EditorType("HostView");
        private static readonly MethodInfo s_getMainView = s_playModeView.GetMethod("GetMainPlayModeView", Static);

        /// <summary>Unity가 현재 메인으로 본 플레이 뷰.</summary>
        internal static EditorWindow ActiveView => (EditorWindow)s_getMainView.Invoke(null, null);

        /// <summary>Game 뷰의 고정 해상도를 정하고 렌더링에 적용된 크기를 돌려준다.</summary>
        public static Vector2Int Set(int width, int height)
        {
            if (width <= 0)
                throw new ArgumentOutOfRangeException(nameof(width));
            if (height <= 0)
                throw new ArgumentOutOfRangeException(nameof(height));

            EditorWindow view = Show(s_gameView, ViewType.GameView);
            PlayModeWindow.SetCustomRenderingResolution((uint)width, (uint)height, $"Idle {width}x{height}");
            return Report(view);
        }

        /// <summary>시뮬레이터로 돌아가 선택된 기기의 렌더링 크기를 돌려준다.</summary>
        public static Vector2Int UseSimulator() => Report(Show(s_simulatorView, ViewType.SimulatorView));

        /// <summary>현재 플레이 뷰의 렌더링 크기를 읽고, 열린 뷰가 없으면 Game 뷰를 연다.</summary>
        public static Vector2Int GetActiveSize()
        {
            EditorWindow view = ActiveView;
            return RenderSize(view != null ? view : Show(s_gameView, ViewType.GameView));
        }

        [MenuItem(Menu + "1080x1920", false, 0)]
        private static void Set1080() => Set(1080, 1920);

        [MenuItem(Menu + "1170x2532", false, 1)]
        private static void Set1170() => Set(1170, 2532);

        [MenuItem(Menu + "1284x2778", false, 2)]
        private static void Set1284() => Set(1284, 2778);

        [MenuItem(Menu + "1440x3200", false, 3)]
        private static void Set1440() => Set(1440, 3200);

        [MenuItem(Menu + "720x1280", false, 4)]
        private static void Set720() => Set(720, 1280);

        [MenuItem(Menu + "1536x2048", false, 5)]
        private static void Set1536() => Set(1536, 2048);

        [MenuItem(Menu + "Simulator", false, 20)]
        private static void ReturnToSimulator() => UseSimulator();

        /// <summary>도킹된 경우 Unity의 Game/Simulator 전환으로 기존 탭과 기기 설정을 이어받는다.</summary>
        private static EditorWindow Show(Type viewType, ViewType kind)
        {
            EditorWindow previous = ActiveView;
            EditorWindow view = null;
            if (previous != null)
            {
                if (previous.GetType() == viewType)
                    view = previous;
                else
                {
                    object host = typeof(EditorWindow).GetField("m_Parent", Instance).GetValue(previous);
                    if (EditorType("DockArea").IsInstanceOfType(host) || EditorType("MaximizedHostView").IsInstanceOfType(host))
                    {
                        PlayModeWindow.SetViewType(kind);
                        view = s_hostView.GetProperty("actualView", Instance).GetValue(host) as EditorWindow;
                    }
                }
            }
            if ((view == null) || (view.GetType() != viewType))
                view = EditorWindow.GetWindow(viewType);
            view.Focus();
            if (ActiveView != view)
                s_playModeView.GetMethod("SetFocus", Instance).Invoke(view, new object[] { true });
            return view;
        }

        /// <summary>뷰의 줌 비율과 독립적으로 실제 렌더 타깃의 픽셀 크기를 구한다.</summary>
        private static Vector2Int RenderSize(EditorWindow view)
        {
            // 시뮬레이터의 PlayModeView.targetSize는 첫 Repaint까지 이전 값을 쥔다.
            object simulator = s_simulatorView.IsInstanceOfType(view)
                ? s_simulatorView.GetProperty("main", Instance).GetValue(view) : null;
            if (simulator != null)
            {
                var size = (Vector2)simulator.GetType().GetProperty("targetSize", Instance).GetValue(simulator);
                return Vector2Int.RoundToInt(size);
            }
            if (!s_gameView.IsInstanceOfType(view))
            {
                PlayModeWindow.GetRenderingResolution(out uint width, out uint height);
                return new Vector2Int((int)width, (int)height);
            }

            var target = (Vector2)s_gameView.GetProperty("targetRenderSize", Instance).GetValue(view);
            return new Vector2Int((int)Math.Round(target.x, MidpointRounding.AwayFromZero),
                (int)Math.Round(target.y, MidpointRounding.AwayFromZero));
        }

        private static Vector2Int Report(EditorWindow view)
        {
            view.Repaint();
            EditorApplication.QueuePlayerLoopUpdate();
            Vector2Int size = RenderSize(view);
            Debug.Log($"[Play Resolution] {view.titleContent.text} {size.x}x{size.y}");
            return size;
        }

        private static Type EditorType(string name) => typeof(EditorWindow).Assembly.GetType($"UnityEditor.{name}", throwOnError: true);
    }
}
