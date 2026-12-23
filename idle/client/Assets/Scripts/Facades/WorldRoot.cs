using PortfolioIdleRpg.Views;
using UnityEngine;
using UnityEngine.Rendering.Universal;
using Object = UnityEngine.Object;

namespace PortfolioIdleRpg.Facades
{
    /// <summary>
    /// WorldFacade의 인스턴스가 올라가는 전투 월드: 루트 오브젝트와 그 아래 카메라 받침(CameraFraming), 받침 아래 직교
    /// 카메라를 처음 쓸 때 만든다. 전투 글자 오버레이는 월드 카메라와 UI 캔버스 사이에 그려진다.
    /// </summary>
    internal static class WorldRoot
    {
        /// <summary>월드 루트 오브젝트의 이름.</summary>
        private const string RootName = "BattleWorld";

        /// <summary>월드 카메라의 배경색.</summary>
        private static readonly Color s_background = new Color(0.12f, 0.14f, 0.18f);

        /// <summary>월드의 루트 오브젝트. 아직 만들지 않았거나 없앴으면 null이다.</summary>
        private static GameObject s_root;

        /// <summary>월드 카메라의 흔들림과 히트스톱.</summary>
        private static HitFeel s_feel;

        /// <summary>전투 띠와 배경을 월드 카메라에 맞추는 받침.</summary>
        private static CameraFraming s_framing;

        /// <summary>월드 카메라의 흔들림과 히트스톱. 월드가 없으면 만든다.</summary>
        internal static HitFeel Feel
        {
            get
            {
                EnsureRoot();
                return s_feel;
            }
        }

        /// <summary>불러온 프리팹을 월드에 만들고 무대라면 카메라 받침에 연결한다.</summary>
        internal static ViewRefs Create(int assetId)
        {
            EnsureRoot();
            ViewRefs view = ResourceFacade.Instantiate(assetId, s_root.transform);
            if (view.TryGetComponent(out StageView stage))
                s_framing.TrackStage(stage);
            if (view.TryGetComponent(out FloatingText text))
                s_framing.AttachText(text, s_root.transform.localToWorldMatrix);
            return view;
        }

        /// <summary>월드와 그 아래의 모든 인스턴스를 없앤다.</summary>
        internal static void DestroyAll()
        {
            if (s_root != null)
            {
                s_root.SetActive(false);
                UiRoot.Discard(s_root);
            }
            s_root = null;
            s_framing = null;
            s_feel = null;
        }

        /// <summary>루트와 카메라 받침, 카메라를 만든다. 카메라는 씬의 카메라 위에 그려지게 한다.</summary>
        private static void EnsureRoot()
        {
            if ((s_root != null) && (s_framing != null) && (s_feel != null))
                return;
            DestroyAll();
            s_root = new GameObject(RootName);
            if (Application.isPlaying)
                Object.DontDestroyOnLoad(s_root);

            // 깊이는 만들기 전에 있던 카메라 가운데 가장 높은 것보다 하나 크게 한다.
            float depth = 0f;
            foreach (Camera other in Camera.allCameras)
                depth = Mathf.Max(depth, other.depth + 1f);

            var rig = new GameObject("CameraRig", typeof(CameraFraming));
            rig.transform.SetParent(s_root.transform, false);
            var cameraObject = new GameObject("Camera", typeof(Camera));
            cameraObject.transform.SetParent(rig.transform, false);
            cameraObject.transform.localPosition = new Vector3(0f, 0f, -10f);
            Camera camera = cameraObject.GetComponent<Camera>();
            camera.orthographic = true;
            camera.clearFlags = CameraClearFlags.SolidColor;
            camera.backgroundColor = s_background;
            camera.depth = depth;
            camera.allowHDR = false;
            camera.allowMSAA = false;
            camera.allowDynamicResolution = false;
            var cameraData = cameraObject.AddComponent<UniversalAdditionalCameraData>();
            cameraData.renderPostProcessing = false;
            cameraData.antialiasing = AntialiasingMode.None;
            var pixelPerfect = cameraObject.AddComponent<PixelPerfectCamera>();
            pixelPerfect.assetsPPU = BattleArt.WorldPixelsPerUnit;
            pixelPerfect.gridSnapping = PixelPerfectCamera.GridSnapping.UpscaleRenderTexture;
            pixelPerfect.cropFrame = PixelPerfectCamera.CropFrame.Windowbox;
            s_framing = rig.GetComponent<CameraFraming>();
            s_framing.Frame(camera, pixelPerfect);
            s_feel = cameraObject.AddComponent<HitFeel>();
        }
    }
}
