// Galmuri의 원래 한 픽셀을 SDF 아틀라스의 한 텍셀로 읽는다.
Shader "PortfolioIdleRpg/UI/Pixel Text"
{
    Properties
    {
        [PerRendererData] _MainTex ("Font Atlas", 2D) = "white" {}
        _FaceColor ("Face Color", Color) = (1, 1, 1, 1)
        _OutlineColor ("Outline Color", Color) = (0, 0, 0, 1)
        _UnderlayColor ("Shadow Color", Color) = (0, 0, 0, 1)
        [HideInInspector] _TextureWidth ("Atlas Width", Float) = 1024
        [HideInInspector] _TextureHeight ("Atlas Height", Float) = 1024
        [HideInInspector] _GradientScale ("Gradient Scale", Float) = 5
        [HideInInspector] _WeightNormal ("Weight Normal", Float) = 0
        [HideInInspector] _WeightBold ("Weight Bold", Float) = 0
        [HideInInspector] _FaceDilate ("Face Dilate", Float) = 0
        [HideInInspector] _OutlineSoftness ("Outline Softness", Float) = 0
        [HideInInspector] _OutlineWidth ("Outline Width", Float) = 0
        [HideInInspector] _ScaleRatioA ("Scale Ratio A", Float) = 1
        [HideInInspector] _ScaleRatioB ("Scale Ratio B", Float) = 1
        [HideInInspector] _ScaleRatioC ("Scale Ratio C", Float) = 1
        [HideInInspector] _UnderlayOffsetX ("Shadow Offset X", Float) = 0
        [HideInInspector] _UnderlayOffsetY ("Shadow Offset Y", Float) = 0
        [HideInInspector] _UnderlayDilate ("Shadow Dilate", Float) = 0
        [HideInInspector] _UnderlaySoftness ("Shadow Softness", Float) = 0
        [HideInInspector] _ClipRect ("Clip Rect", Vector) = (-32767, -32767, 32767, 32767)
        [HideInInspector] _StencilComp ("Stencil Comparison", Float) = 8
        [HideInInspector] _Stencil ("Stencil ID", Float) = 0
        [HideInInspector] _StencilOp ("Stencil Operation", Float) = 0
        [HideInInspector] _StencilWriteMask ("Stencil Write Mask", Float) = 255
        [HideInInspector] _StencilReadMask ("Stencil Read Mask", Float) = 255
        [HideInInspector] _ColorMask ("Color Mask", Float) = 15
        [HideInInspector] _CullMode ("Cull Mode", Float) = 0
    }

    SubShader
    {
        Tags { "Queue"="Transparent" "IgnoreProjector"="True" "RenderType"="Transparent" }
        Stencil
        {
            Ref [_Stencil]
            Comp [_StencilComp]
            Pass [_StencilOp]
            ReadMask [_StencilReadMask]
            WriteMask [_StencilWriteMask]
        }
        Cull [_CullMode]
        ZWrite Off
        ZTest [unity_GUIZTestMode]
        Blend One OneMinusSrcAlpha
        ColorMask [_ColorMask]

        Pass
        {
            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag
            #pragma shader_feature_local _ OUTLINE_ON BATTLE_OUTLINE_ON
            #pragma shader_feature_local _ RATIOS_OFF
            #pragma multi_compile_local _ UNITY_UI_CLIP_RECT
            #pragma multi_compile_local _ UNITY_UI_ALPHACLIP
            #include "UnityCG.cginc"
            #include "UnityUI.cginc"

            struct Attributes
            {
                float4 position : POSITION;
                float2 uv : TEXCOORD0;
                half4 color : COLOR;
            };

            struct Varyings
            {
                float4 position : SV_POSITION;
                float2 uv : TEXCOORD0;
                float2 localPosition : TEXCOORD1;
                half4 color : COLOR;
            };

            sampler2D _MainTex;
            float _TextureWidth;
            float _TextureHeight;
            float4 _ClipRect;
            half4 _FaceColor;
            half4 _OutlineColor;

            Varyings Vert(Attributes input)
            {
                Varyings output;
                output.position = UnityPixelSnap(UnityObjectToClipPos(input.position));
                output.localPosition = input.position.xy;
                output.uv = input.uv;
                output.color = input.color;
                return output;
            }

            half Glyph(float2 uv)
            {
                return step(0.5h, tex2D(_MainTex, uv).a);
            }

            half4 Frag(Varyings input) : SV_Target
            {
                // TMP가 추가한 페이지의 필터에 상관없이 텍셀의 정중앙만 읽는다.
                float2 atlasSize = float2(_TextureWidth, _TextureHeight);
                float2 pixel = rcp(atlasSize);
                float2 uv = (floor(input.uv * atlasSize) + 0.5) * pixel;
                half face = Glyph(uv);
                half4 result = half4(_FaceColor.rgb * input.color.rgb, _FaceColor.a);
                #if defined(OUTLINE_ON) || defined(BATTLE_OUTLINE_ON)
                    // UI는 획 바로 아래 한 칸에 그림자를 둔다.
                    half4 edge = _OutlineColor;
                    half border = Glyph(uv + float2(0, pixel.y));
                    #if defined(BATTLE_OUTLINE_ON)
                        // 전투 글자는 대각선까지 둘러 점과 대각선 획에도 테두리를 남긴다.
                        border = max(border, Glyph(uv - float2(0, pixel.y)));
                        border = max(border, Glyph(uv + float2(pixel.x, 0)));
                        border = max(border, Glyph(uv - float2(pixel.x, 0)));
                        border = max(border, Glyph(uv + pixel));
                        border = max(border, Glyph(uv - pixel));
                        border = max(border, Glyph(uv + float2(pixel.x, -pixel.y)));
                        border = max(border, Glyph(uv + float2(-pixel.x, pixel.y)));
                    #endif
                    edge.a *= border;
                    result = lerp(edge, result, face);
                #else
                    result.a *= face;
                #endif
                result.a *= input.color.a;
                #if defined(UNITY_UI_CLIP_RECT)
                    result.a *= UnityGet2DClipping(input.localPosition, _ClipRect);
                #endif
                #if defined(UNITY_UI_ALPHACLIP)
                    clip(result.a - 0.001h);
                #endif
                result.rgb *= result.a;
                return result;
            }
            ENDHLSL
        }
    }
}
