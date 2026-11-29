using System;
using UnityEditor;
using UnityEngine;
using UnityEngine.Rendering.Universal;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>모바일과 PC에서 전투의 Pixel Perfect Camera를 지원하는 2D Renderer를 기본으로 지정한다.</summary>
    public static class PixelPerfectSetup
    {
        /// <summary>기존 렌더러와 나란히 두는 공용 2D Renderer 데이터.</summary>
        private const string RendererPath = "Assets/Settings/PixelPerfect_Renderer.asset";

        /// <summary>기존 항목의 인덱스를 유지하며 두 품질 설정에 같은 2D Renderer를 연결한다.</summary>
        [MenuItem("Tools/Rendering/Setup Pixel Perfect")]
        public static void Setup()
        {
            UniversalRenderPipelineAsset mobile = LoadPipeline("Mobile_RPAsset");
            UniversalRenderPipelineAsset pc = LoadPipeline("PC_RPAsset");
            var renderer = AssetDatabase.LoadAssetAtPath<Renderer2DData>(RendererPath);
            if (renderer == null)
            {
                if (AssetDatabase.LoadMainAssetAtPath(RendererPath) != null)
                    throw new InvalidOperationException($"A different asset already exists at {RendererPath}");
                renderer = ScriptableObject.CreateInstance<Renderer2DData>();
                AssetDatabase.CreateAsset(renderer, RendererPath);
            }

            using var settings = new SerializedObject(renderer);
            SerializedProperty material = settings.FindProperty("m_DefaultMaterialType");
            material.enumValueIndex = Array.IndexOf(material.enumNames, "Unlit");
            settings.FindProperty("m_PostProcessData").objectReferenceValue = null;
            settings.FindProperty("m_TransparencySortMode").intValue = (int)TransparencySortMode.CustomAxis;
            settings.FindProperty("m_TransparencySortAxis").vector3Value = Vector3.up;
            settings.ApplyModifiedPropertiesWithoutUndo();

            SetDefaultRenderer(mobile, renderer);
            SetDefaultRenderer(pc, renderer);
            AssetDatabase.SaveAssets();
            Debug.Log($"[Rendering] Set {RendererPath} as the default renderer for Mobile and PC");
        }

        /// <summary>프로젝트에서 이미 쓰는 URP 에셋을 읽는다.</summary>
        private static UniversalRenderPipelineAsset LoadPipeline(string name)
        {
            string path = $"Assets/Settings/{name}.asset";
            return AssetDatabase.LoadAssetAtPath<UniversalRenderPipelineAsset>(path)
                ?? throw new InvalidOperationException($"No URP asset at {path}");
        }

        /// <summary>렌더러가 목록에 있으면 그 항목을 쓰고, 없으면 맨 뒤에 한 번만 더한다.</summary>
        private static void SetDefaultRenderer(UniversalRenderPipelineAsset pipeline, Renderer2DData renderer)
        {
            using var settings = new SerializedObject(pipeline);
            SerializedProperty list = settings.FindProperty("m_RendererDataList");
            int index = 0;
            while ((index < list.arraySize) && (list.GetArrayElementAtIndex(index).objectReferenceValue != renderer))
                index++;

            if (index == list.arraySize)
            {
                list.arraySize++;
                list.GetArrayElementAtIndex(index).objectReferenceValue = renderer;
            }
            settings.FindProperty("m_DefaultRendererIndex").intValue = index;
            settings.ApplyModifiedPropertiesWithoutUndo();
        }
    }
}
