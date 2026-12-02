#pragma once
// Letras finas dibujadas como trazos (generado)
struct ThinStroke { const float* pts; int n; };
struct ThinGlyph { char c; float w; const ThinStroke* strokes; int numStrokes; };
static const float thin_F_0[] = { 0.0000f,1.0000f,0.0000f,0.0000f,0.7800f,0.0000f };
static const float thin_F_1[] = { 0.0000f,0.5000f,0.6200f,0.5000f };
static const ThinStroke thin_F[] = { { thin_F_0, 3 }, { thin_F_1, 2 } };
static const float thin_R_0[] = { 0.0000f,1.0000f,0.0000f,0.0000f,0.5000f,0.0000f,0.5000f,0.0000f,0.5469f,0.0039f,0.5923f,0.0157f,0.6350f,0.0348f,0.6736f,0.0608f,0.7068f,0.0929f,0.7338f,0.1300f,0.7537f,0.1711f,0.7659f,0.2149f,0.7700f,0.2600f,0.7659f,0.3051f,0.7537f,0.3489f,0.7338f,0.3900f,0.7068f,0.4271f,0.6736f,0.4592f,0.6350f,0.4852f,0.5923f,0.5043f,0.5469f,0.5161f,0.5000f,0.5200f,0.0000f,0.5200f };
static const float thin_R_1[] = { 0.4200f,0.5200f,0.8000f,1.0000f };
static const ThinStroke thin_R[] = { { thin_R_0, 23 }, { thin_R_1, 2 } };
static const float thin_I_0[] = { 0.0000f,0.0000f,0.0000f,1.0000f };
static const ThinStroke thin_I[] = { { thin_I_0, 2 } };
static const float thin_S_0[] = { 0.8006f,0.1443f,0.7632f,0.1059f,0.7148f,0.0719f,0.6571f,0.0437f,0.5919f,0.0219f,0.5213f,0.0074f,0.4475f,0.0005f,0.3728f,0.0016f,0.2995f,0.0105f,0.2301f,0.0270f,0.1668f,0.0506f,0.1114f,0.0804f,0.0658f,0.1157f,0.0314f,0.1552f,0.0093f,0.1977f,0.0002f,0.2418f,0.0044f,0.2862f,0.0218f,0.3295f,0.0518f,0.3702f,0.0934f,0.4072f,0.1454f,0.4392f,0.2060f,0.4651f,0.2735f,0.4843f,0.3456f,0.4960f,0.4200f,0.5000f,0.4944f,0.5040f,0.5665f,0.5157f,0.6340f,0.5349f,0.6946f,0.5608f,0.7466f,0.5928f,0.7882f,0.6298f,0.8182f,0.6705f,0.8356f,0.7138f,0.8398f,0.7582f,0.8307f,0.8023f,0.8086f,0.8448f,0.7742f,0.8843f,0.7286f,0.9196f,0.6732f,0.9494f,0.6099f,0.9730f,0.5405f,0.9895f,0.4672f,0.9984f,0.3925f,0.9995f,0.3187f,0.9926f,0.2481f,0.9781f,0.1829f,0.9563f,0.1252f,0.9281f,0.0768f,0.8941f,0.0394f,0.8557f };
static const ThinStroke thin_S[] = { { thin_S_0, 49 } };
static const float thin_A_0[] = { 0.0000f,1.0000f,0.4500f,0.0000f,0.9000f,1.0000f };
static const float thin_A_1[] = { 0.1600f,0.6800f,0.7400f,0.6800f };
static const ThinStroke thin_A[] = { { thin_A_0, 3 }, { thin_A_1, 2 } };
static const float thin_O_0[] = { 0.5000f,0.0000f,0.5782f,0.0062f,0.6545f,0.0245f,0.7270f,0.0545f,0.7939f,0.0955f,0.8536f,0.1464f,0.9045f,0.2061f,0.9455f,0.2730f,0.9755f,0.3455f,0.9938f,0.4218f,1.0000f,0.5000f,0.9938f,0.5782f,0.9755f,0.6545f,0.9455f,0.7270f,0.9045f,0.7939f,0.8536f,0.8536f,0.7939f,0.9045f,0.7270f,0.9455f,0.6545f,0.9755f,0.5782f,0.9938f,0.5000f,1.0000f,0.4218f,0.9938f,0.3455f,0.9755f,0.2730f,0.9455f,0.2061f,0.9045f,0.1464f,0.8536f,0.0955f,0.7939f,0.0545f,0.7270f,0.0245f,0.6545f,0.0062f,0.5782f,0.0000f,0.5000f,0.0062f,0.4218f,0.0245f,0.3455f,0.0545f,0.2730f,0.0955f,0.2061f,0.1464f,0.1464f,0.2061f,0.0955f,0.2730f,0.0545f,0.3455f,0.0245f,0.4218f,0.0062f,0.5000f,0.0000f };
static const ThinStroke thin_O[] = { { thin_O_0, 41 } };
static const float thin_D_0[] = { 0.0000f,1.0000f,0.0000f,0.0000f,0.3800f,0.0000f,0.3800f,0.0000f,0.4529f,0.0076f,0.5236f,0.0302f,0.5900f,0.0670f,0.6500f,0.1170f,0.7017f,0.1786f,0.7437f,0.2500f,0.7747f,0.3290f,0.7936f,0.4132f,0.8000f,0.5000f,0.7936f,0.5868f,0.7747f,0.6710f,0.7437f,0.7500f,0.7017f,0.8214f,0.6500f,0.8830f,0.5900f,0.9330f,0.5236f,0.9698f,0.4529f,0.9924f,0.3800f,1.0000f,0.0000f,1.0000f };
static const ThinStroke thin_D[] = { { thin_D_0, 23 } };
static const float thin_E_0[] = { 0.8000f,0.0000f,0.0000f,0.0000f,0.0000f,1.0000f,0.8000f,1.0000f };
static const float thin_E_1[] = { 0.0000f,0.5000f,0.6200f,0.5000f };
static const ThinStroke thin_E[] = { { thin_E_0, 4 }, { thin_E_1, 2 } };
static const float thin_T_0[] = { 0.0000f,0.0000f,0.9000f,0.0000f };
static const float thin_T_1[] = { 0.4500f,0.0000f,0.4500f,1.0000f };
static const ThinStroke thin_T[] = { { thin_T_0, 2 }, { thin_T_1, 2 } };
static const float thin_X_0[] = { 0.0000f,0.0000f,0.8500f,1.0000f };
static const float thin_X_1[] = { 0.8500f,0.0000f,0.0000f,1.0000f };
static const ThinStroke thin_X[] = { { thin_X_0, 2 }, { thin_X_1, 2 } };
static const float thin_U_0[] = { 0.0000f,0.0000f,0.0000f,0.6000f,0.0000f,0.6000f,0.0061f,0.6695f,0.0241f,0.7368f,0.0536f,0.8000f,0.0936f,0.8571f,0.1429f,0.9064f,0.2000f,0.9464f,0.2632f,0.9759f,0.3305f,0.9939f,0.4000f,1.0000f,0.4695f,0.9939f,0.5368f,0.9759f,0.6000f,0.9464f,0.6571f,0.9064f,0.7064f,0.8571f,0.7464f,0.8000f,0.7759f,0.7368f,0.7939f,0.6695f,0.8000f,0.6000f,0.8000f,0.0000f };
static const ThinStroke thin_U[] = { { thin_U_0, 22 } };
static const ThinGlyph thinGlyphs[] = {
    { 'F', 0.78f, thin_F, 2 },
    { 'R', 0.8f, thin_R, 2 },
    { 'I', 0.0f, thin_I, 1 },
    { 'S', 0.84f, thin_S, 1 },
    { 'A', 0.9f, thin_A, 2 },
    { 'O', 1.0f, thin_O, 1 },
    { 'D', 0.8f, thin_D, 1 },
    { 'E', 0.8f, thin_E, 2 },
    { 'T', 0.9f, thin_T, 2 },
    { 'X', 0.85f, thin_X, 2 },
    { 'U', 0.8f, thin_U, 1 }
};
static const int numThinGlyphs = 11;
