// uGUI의 잘라내기와 스텐실을 유지하고 정점만 Windowbox의 아트 픽셀 경계에 맞춘다.
Shader "PortfolioIdleRpg/UI/Pixel Art"
{
    Properties
    {
        [PerRendererData] _MainTex ("Sprite Texture", 2D) = "white" {}
        _Color ("Tint", Color) = (1, 1, 1, 1)
        _StencilComp ("Stencil Comparison", Float) = 8
        _Stencil ("Stencil ID", Float) = 0
        _StencilOp ("Stencil Operation", Float) = 0
        _StencilWriteMask ("Stencil Write Mask", Float) = 255
        _StencilReadMask ("Stencil Read Mask", Float) = 255
        _ColorMask ("Color Mask", Float) = 15
        [Toggle(UNITY_UI_ALPHACLIP)] _UseUIAlphaClip ("Use Alpha Clip", Float) = 0
    }

    SubShader
    {
        Tags { "Queue"="Transparent" "IgnoreProjector"="True" "RenderType"="Transparent" "CanUseSpriteAtlas"="True" }
        Stencil
        {
            Ref [_Stencil]
            Comp [_StencilComp]
            Pass [_StencilOp]
            ReadMask [_StencilReadMask]
            WriteMask [_StencilWriteMask]
        }
        Cull Off
        Lighting Off
        ZWrite Off
        ZTest [unity_GUIZTestMode]
        Blend One OneMinusSrcAlpha
        ColorMask [_ColorMask]

        Pass
        {
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #pragma multi_compile_local _ UNITY_UI_CLIP_RECT
            #pragma multi_compile_local _ UNITY_UI_ALPHACLIP
            #include "UnityCG.cginc"
            #include "UnityUI.cginc"

            struct Attributes
            {
                float4 position : POSITION;
                half4 color : COLOR;
                float2 uv : TEXCOORD0;
            };

            struct Varyings
            {
                float4 position : SV_POSITION;
                half4 color : COLOR;
                float2 uv : TEXCOORD0;
                float2 localPosition : TEXCOORD1;
            };

            sampler2D _MainTex;
            half4 _Color;
            half4 _TextureSampleAdd;
            float4 _ClipRect;
            float4 _UiArtGrid;

            Varyings Vert(Attributes input)
            {
                Varyings output;
                float4 clip = UnityObjectToClipPos(input.position);
                if (_UiArtGrid.z > 0.0)
                {
                    float2 axis = float2(1.0, _ProjectionParams.x);
                    float2 pixel = (clip.xy / clip.w * axis * 0.5 + 0.5) * _ScreenParams.xy;
                    float2 gridPosition = (pixel - _UiArtGrid.xy) / _UiArtGrid.z;
                    float2 snapped = (floor(gridPosition + 0.5001) * _UiArtGrid.z + _UiArtGrid.xy);
                    clip.xy += (snapped - pixel) * (2.0 * clip.w / _ScreenParams.xy) * axis;
                }
                output.position = clip;
                output.color = input.color * _Color;
                output.uv = input.uv;
                output.localPosition = input.position.xy;
                return output;
            }

            half4 Frag(Varyings input) : SV_Target
            {
                half4 color = (tex2D(_MainTex, input.uv) + _TextureSampleAdd) * input.color;
                #if defined(UNITY_UI_CLIP_RECT)
                    color.a *= UnityGet2DClipping(input.localPosition, _ClipRect);
                #endif
                #if defined(UNITY_UI_ALPHACLIP)
                    clip(color.a - 0.001h);
                #endif
                color.rgb *= color.a;
                return color;
            }
            ENDHLSL
        }
    }
}
