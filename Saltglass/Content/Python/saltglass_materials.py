"""Builds the materials of SALTGLASS in /Game/Materials.

The editor runs this by itself when the materials are missing or older than this file (init_unreal.py).
By hand: Tools > Execute Python Script, or, without opening the editor,

    UnrealEditor-Cmd Saltglass.uproject -run=pythonscript -script="saltglass_materials.py"

Every surface is one Custom node of shader code between plain inputs and the material's outputs.
Source/Saltglass/Unreal/SgMeshSection.h lists what the vertices carry; SgDirector.cpp sets the parameters.
Positions arrive in centimetres; the code works in metres.
"""
import hashlib
import os

import unreal

FOLDER = '/Game/Materials'
STAMP = 'SaltglassStamp'


# ---- Shader code ------------------------------------------------------------------------------------

# The colour of the sky by direction, from the table that the core works out for air (Core/SgAtmosphere.h).
SKY_CODE = '''
struct FSgSky
{
	float3 SunDir;
	float Lightning;
	float3 Look(Texture2D Tex, SamplerState TexSampler, float3 D)
	{
		float F = length(D.xy) * max(length(SunDir.xy), 0.0001), C = F > 0.00001 ? clamp(dot(D.xy, SunDir.xy) / F, -1.0, 1.0) : 0.0;
		float V = clamp(0.5 + 0.5 * sign(D.z) * sqrt(abs(D.z)), 0.5 / 64.0, 63.5 / 64.0);
		return Texture2DSampleLevel(Tex, TexSampler, float2(sqrt(0.5 - 0.5 * C), V / 6.0), 0.0).rgb + float3(0.55, 0.65, 0.85) * Lightning * (0.35 + 0.65 * max(D.z, 0.0));
	}
};
FSgSky Sky;
Sky.SunDir = SunDir; Sky.Lightning = Lightning;
'''

# Everything solid but the ground: plated metal, and walls with windows, told apart by Kind.y.
SURFACE_CODE = '''
struct FSgRooms
{
	float Hash(float2 P)
	{
		return frac(sin(dot(P, float2(12.9898, 78.233))) * 43758.5453);
	}
	// Interior mapping: behind each pane lies a room that is not there. The line of sight is followed to the
	// wall, floor or ceiling that it meets first. P: place on the pane, D: direction (right, up, inwards).
	float3 Look(float2 P, float3 D, float2 Cell, float On, float Night, float3 Daylight)
	{
		float3 Size = float3(3.4, 3.8, 4.6), T = (float3(D.x > 0.0 ? Size.x : 0.0, D.y > 0.0 ? Size.y : 0.0, Size.z) - float3(P, 0.0)) / D;
		float S = Hash(Cell + 17.0), K = min(T.x, min(T.y, T.z));
		float3 Q = float3(P, 0.0) + D * K, Walls = lerp(lerp(float3(0.62, 0.54, 0.42), float3(0.40, 0.50, 0.52), Hash(Cell + 3.0)), float3(0.66, 0.42, 0.32), step(0.8, S)), C;
		if (K == T.z)
		{
			C = Walls * (0.92 - 0.55 * step(abs(Q.x - 0.8 - 1.6 * S), 0.45) * step(Q.y, 2.2)); // with a door
		}
		else if (K == T.x)
		{
			C = Walls * 0.72;
		}
		else
		{
			C = D.y > 0.0 ? float3(0.80, 0.80, 0.80) : float3(0.24, 0.16, 0.10);
		}
		// Something stands in the room: a shelf, a table, a screen.
		float H = (1.2 + 2.4 * Hash(Cell + 9.0)) / D.z;
		float3 At = float3(P, 0.0) + D * H;
		if (H < K && At.y < 0.5 + 1.5 * Hash(Cell + 5.0) && abs(At.x - 0.6 - 2.2 * Hash(Cell + 7.0)) < 0.55)
		{
			C = Walls * float3(0.30, 0.26, 0.24);
			Q = At;
		}
		float3 ToLamp = Q - float3(Size.x * 0.5, Size.y - 0.3, Size.z * 0.5);
		float3 Lamp = lerp(float3(1.0, 0.66, 0.30), float3(0.75, 0.88, 1.0), step(0.78, Hash(Cell + 21.0))) * On, Day = Daylight * exp(-Q.z * 0.45);
		C *= Lamp * (0.10 + 2.3 * Night) * 1.5 / (1.0 + 0.55 * dot(ToLamp, ToLamp)) + Day;
		float Blind = step(Size.y * (0.78 - 0.45 * Hash(Cell + 13.0) * step(0.55, Hash(Cell + 11.0))), P.y); // some blinds are half down
		return lerp(C, float3(0.70, 0.64, 0.52) * (Day * 1.4 + Lamp * (0.02 + 0.45 * Night)), Blind);
	}
};
FSgRooms Rooms;
float3 L = Local * 0.01, Base = Paint * Paint;
float Dist = length(World - Eye) * 0.01, Rough = max(Coat.y, 0.06);
float3 Shine = Base * Kind.x * Glow;
int Detail = (int)(Kind.y + 0.5);

if (Detail == 1) // plated metal
{
	float3 Q = abs(frac(L * float3(0.62, 0.9, 0.9)) - 0.5), W = fwidth(L) * 1.2 + 0.012;
	float Seam = smoothstep(0.0, W.x, 0.5 - Q.x), Clear = 1.0 - smoothstep(20.0, 130.0, Dist);
	Base *= lerp(1.0, 0.72 + 0.28 * Seam, Clear * 0.8) * (0.93 + 0.14 * Texture2DSample(Noise, NoiseSampler, L.xy * 0.13 + L.z * 0.1).g);
	Rough = clamp(Rough + (Texture2DSample(Noise, NoiseSampler, L.xz * 0.21).r - 0.5) * 0.18, 0.08, 1.0);
}
else if (Detail == 2 && abs(LocalNormal.z) < 0.5) // walls with windows
{
	bool Across = abs(LocalNormal.x) > abs(LocalNormal.y);
	float2 U = (Across ? L.yz : L.xz) / float2(3.4, 3.8), F = frac(U);
	float2 Cell = floor(U) + floor(Paint.rg * 90.0);
	float Pane = step(0.22, F.x) * step(F.x, 0.80) * step(0.28, F.y) * step(F.y, 0.78);
	float Lit = step(0.52, Rooms.Hash(Cell)), Away = smoothstep(900.0, 3500.0, Dist);
	float3 Inside = float3(1.0, 0.66, 0.30) * lerp(Lit, 0.45, Away) * (0.05 + 1.5 * Night);
	if (Pane > 0.5 && Dist < 1500.0)
	{
		float3 D = normalize(L - LocalEye * 0.01);
		float3 Way = float3(Across ? D.y : D.x, D.z, max(-dot(D, normalize(float3(LocalNormal.xy, 0.0))), 0.02)) + 0.0001;
		Inside = lerp(Rooms.Look(F * float2(3.4, 3.8), Way, Cell, Lit, Night, Daylight), Inside, smoothstep(500.0, 1500.0, Dist));
	}
	Pane = lerp(Pane, 0.30, Away);
	Base = lerp(Base, float3(0.03, 0.05, 0.06), Pane * 0.8);
	Rough = lerp(Rough, 0.12, Pane);
	Shine += Inside * Pane;
}
else if (Detail == 3) // painted aircraft skin
{
	// Panels follow the frames: seams across the body, others along it, moved from strip to strip.
	float3 Wide3 = max(fwidth(L), 0.0001), A = abs(LocalNormal);
	bool OnSide = A.y > max(A.x, A.z);
	float2 U = OnSide ? L.xz : L.xy, Wide = OnSide ? Wide3.xz : Wide3.xy;
	float Across = U.y / 0.80 + 0.30 * sin(U.y * 2.3), Strip = floor(Across), Len = 1.3 + 2.2 * Rooms.Hash(float2(Strip, 8.0));
	float Along = (U.x + 3.0 * Rooms.Hash(float2(Strip, 3.0))) / Len;
	Along += 0.13 * sin(Along * 5.1);
	float2 Cell = floor(float2(Along, Across)), F = frac(float2(Along, Across));
	float2 Gap = min(F, 1.0 - F) * float2(Len, 0.80), Edge = 1.0 - smoothstep(0.004, 0.010 + Wide * 1.1, Gap);
	Edge *= saturate(0.012 / Wide); // seams fade before they get thinner than a pixel
	float Seam = max(Edge.x, Edge.y), Close = 1.0 - smoothstep(0.004, 0.012, max(Wide.x, Wide.y));
	if (Close > 0.0) // fasteners beside the seams
	{
		float2 Row = abs(Gap - 0.035), Dot = abs(frac(U.yx / 0.055) - 0.5) * 0.055;
		Seam = max(Seam, Close * 0.55 * max(step(length(float2(Row.x, Dot.x)), 0.006), step(length(float2(Row.y, Dot.y)), 0.006)));
	}
	float Tone = Rooms.Hash(Cell + 31.0), Dirt = Texture2DSample(Noise, NoiseSampler, float2(L.x * 0.05, U.y * 0.9)).r, Spot = Texture2DSample(Noise, NoiseSampler, U * 0.35).g;
	Base *= (1.0 - 0.34 * Seam) * (0.975 + 0.05 * Tone) * (0.90 + 0.20 * Dirt);
	Base = lerp(Base, Base * float3(0.80, 0.78, 0.74), smoothstep(0.55, 0.9, Spot) * 0.5); // grime
	Base = lerp(Base, dot(Base, 0.33) * 1.25, smoothstep(0.62, 0.30, Spot) * 0.10); // bleached by the sun
	Rough = clamp(Rough + (Spot - 0.5) * 0.22 + (Tone - 0.5) * 0.08 + Seam * 0.2, 0.12, 1.0);
}
else if (Detail == 4) // metal that has been hot: straw, violet and blue bands
{
	float Heat = Texture2DSample(Noise, NoiseSampler, float2(L.x * 0.32, atan2(L.z, L.y) * 0.6)).r * 0.7 + 0.35 * frac(L.x * 0.37);
	float3 Tint = lerp(float3(1.0, 0.86, 0.62), lerp(float3(0.78, 0.62, 0.80), float3(0.58, 0.72, 0.95), smoothstep(0.55, 0.8, Heat)), smoothstep(0.35, 0.6, Heat));
	Base *= lerp(1.0, Tint, 0.55) * (0.85 + 0.3 * Texture2DSample(Noise, NoiseSampler, L.xy * float2(0.5, 3.0)).g);
	Rough = clamp(Rough + (Heat - 0.5) * 0.25, 0.12, 1.0);
}

OutMetal = Coat.x;
OutRough = Rough;
OutShine = lerp(Shine, float3(2.4, 1.5, 0.8), Flash * 0.65); // struck a moment ago
return saturate(Base) * (1.0 - 0.65 * Flash);
'''

# Canopies and head-up displays: a little tint, and more to see in them the flatter one looks.
GLASS_CODE = '''
float Edge = pow(1.0 - saturate(abs(dot(normalize(WorldNormal), ToEye))), 4.0);
OutRough = 0.04;
OutOpacity = 0.16 + 0.50 * Edge;
return Paint * Paint * 0.35;
'''

# Texture splatting: four materials, mixed by weights in the vertices. Each has two colours, a roughness
# and a style (sg::GroundStyle: sand, plants, rock, snow, salt), and its own close-up pattern in Patterns.
GROUND_CODE = '''
struct FSgGround
{
	float4 Pattern(Texture2D Tex, SamplerState TexSampler, float2 Flat, float2 Wall, float Cliff, float Size)
	{
		return lerp(Texture2DSample(Tex, TexSampler, Flat / Size), Texture2DSample(Tex, TexSampler, Wall * float2(0.55, 1.0) / Size), Cliff); // walls show their bedding
	}
};
FSgGround Ground;
float3 P = World * 0.01, N = normalize(WorldNormal);
float Dist = length(World - Eye) * 0.01, Cliff = smoothstep(0.80, 0.62, N.z), Run = (P.x - P.y) * 0.7;
float2 Wall = float2(Run, P.z);
float4 Weight = float4(Weights, Weight3);
float4 First[4], Second[4];
First[0] = float4(LayerA0, LayerA0W); First[1] = float4(LayerA1, LayerA1W); First[2] = float4(LayerA2, LayerA2W); First[3] = float4(LayerA3, LayerA3W);
Second[0] = float4(LayerB0, LayerB0W); Second[1] = float4(LayerB1, LayerB1W); Second[2] = float4(LayerB2, LayerB2W); Second[3] = float4(LayerB3, LayerB3W);

// What running water left behind: finer slopes than the far grids have, and gullies.
float2 Spot = (P.xy - ReliefBox.xy) * float2(ReliefBox.z, ReliefBoxW), Rim = min(Spot, 1.0 - Spot);
float Worn = smoothstep(0.0, 0.03, min(Rim.x, Rim.y));
float4 Marks = Texture2DSample(Relief, ReliefSampler, Spot);
float2 Slope = Marks.xy * 2.0 - 1.0;
N = normalize(lerp(N, float3(Slope, sqrt(max(1.0 - dot(Slope, Slope), 0.02))), Worn * smoothstep(2500.0, 7000.0, Dist)));
float Flow = smoothstep(0.35, 0.85, Marks.z) * Worn;

float4 Near = Ground.Pattern(Patterns, PatternsSampler, P.xy, Wall, Cliff, 17.0), Mid = Ground.Pattern(Patterns, PatternsSampler, P.xy, Wall, Cliff, 83.0), Far = Ground.Pattern(Patterns, PatternsSampler, P.yx, Wall, Cliff, 410.0);
float4 B = Texture2DSample(Noise, NoiseSampler, P.xy / 730.0), Big = Texture2DSample(Noise, NoiseSampler, P.yx / 5300.0);
float K0 = 1.0 - smoothstep(60.0, 500.0, Dist), K1 = 1.0 - smoothstep(400.0, 3500.0, Dist);
float4 Grain = 0.5 + (Near - 0.5) * 0.45 * K0 + (Mid - 0.5) * float4(0.45, 0.7, 0.8, 0.8) * K1 + (Far - 0.5) * float4(0.25, 0.4, 0.5, 0.4);

// Where two materials meet, the one that stands higher here shows.
float4 Tall = 0.0, Used = 0.0, Pick[4];
for (int I = 0; I < 4; ++I)
{
	float Style = Second[I].w;
	Pick[I] = Style < 0.5 ? float4(1.0, 0.0, 0.0, 0.0) : (Style < 1.5 ? float4(0.0, 1.0, 0.0, 0.0) : (Style < 2.5 ? float4(0.0, 0.0, 1.0, 0.0) : (Style < 3.5 ? float4(0.5, 0.0, 0.0, 0.0) : float4(0.0, 0.0, 0.0, 1.0))));
	Tall[I] = Weight[I] > 0.01 ? Weight[I] + (dot(Pick[I], Grain) - 0.5) * 0.55 * min(Weight[I] * 6.0, 1.0) : 0.0;
}
float Best = max(max(Tall.x, Tall.y), max(Tall.z, Tall.w)), Rough = 0.0, All = 0.0, Rock = 0.0, Salt = 0.0;
float3 Base = 0.0;
for (int J = 0; J < 4; ++J)
{
	float W = Weight[J] > 0.01 ? max(Tall[J] - Best + 0.24, 0.0) : 0.0, Style = Second[J].w;
	float G = Style > 2.5 && Style < 3.5 ? 0.5 + (Grain.r - 0.5) * 0.25 : dot(Pick[J], Grain);
	Base += W * lerp(First[J].rgb, Second[J].rgb, saturate(B.r * 0.7 + Big.g * 0.6 - 0.15)) * (Style > 3.5 ? 1.0 : 0.45 + 1.1 * G);
	Rough += W * First[J].w;
	Used += W * Pick[J];
	All += W;
	Rock += Style > 1.5 && Style < 2.5 ? W : 0.0;
	Salt += Style > 3.5 ? W : 0.0;
}
All = max(All, 0.0001);
Base /= All; Rough /= All; Used /= All; Rock /= All; Salt /= All;
Base *= 0.80 + 0.40 * B.g;

// Bedding planes bend gently; warm rock shows them most.
float Warm = clamp((Base.r - Base.b) * 4.0, 0.15, 1.0), Bed = P.z + (Texture2DSample(Noise, NoiseSampler, P.xy / 3100.0).g - 0.5) * 160.0 + (B.r - 0.5) * 22.0;
float Strata = Texture2DSample(Noise, NoiseSampler, float2(0.31, Bed / 420.0)).r * 0.6 + Texture2DSample(Noise, NoiseSampler, float2(0.77 + Run / 90000.0, Bed / 130.0)).r * 0.4;
Base *= lerp(1.0, 0.66 + 0.68 * Strata, Rock * Warm * smoothstep(0.985, 0.90, N.z));
Base *= 1.0 - 0.28 * Flow * (1.0 - Salt); // damp beds of streams

// Bumps follow the surface: along the ground, or along and up a wall.
float2 AlongX = float2(1.2, 0.0), AlongY = float2(0.0, 1.2);
float BumpX = dot(Used, Ground.Pattern(Patterns, PatternsSampler, P.xy + AlongX, Wall + AlongX, Cliff, 83.0) - Mid), BumpY = dot(Used, Ground.Pattern(Patterns, PatternsSampler, P.xy + AlongY, Wall + AlongY, Cliff, 83.0) - Mid);
float3 Sideways = normalize(lerp(float3(1.0, 0.0, 0.0), float3(0.7, -0.7, 0.0), Cliff)), Upwards = lerp(float3(0.0, 1.0, 0.0), float3(0.0, 0.0, 1.0), Cliff);
N = normalize(N - (Sideways * BumpX + Upwards * BumpY) * (1.9 - 1.1 * Used.r - 1.6 * Salt) * K1);

// Salt pans: plates with raised edges, and brine that mirrors the sky.
float Ridge = smoothstep(0.55, 0.75, Mid.a), Brine = smoothstep(0.38, 0.60, Big.g + (B.r - 0.5) * 0.35) * (1.0 - 0.8 * Ridge * K1);
Base *= lerp(1.0, (0.52 + 0.16 * B.g) * (1.0 + 0.35 * Ridge * K1) * lerp(1.0, 0.36, Brine), Salt);
Rough = lerp(Rough, lerp(0.62, 0.10, Brine), Salt);
float Wet = smoothstep(Shore + 1.8, Shore - 1.0, P.z); // wet sand, then the bed of the sea
Base = lerp(Base, float3(0.035, 0.085, 0.076), Wet * (0.35 + 0.55 * smoothstep(Shore, Shore - 6.0, P.z)));

// Standing brine mirrors far more light than a dielectric may, so part of it counts as metal of the same colour.
float Mirror = 0.7 * Brine * Salt;
OutMetal = Mirror;
OutRough = max(lerp(Rough, 0.35, Wet), 0.06);
OutNormal = N;
return saturate(Base / (1.0 - Mirror));
'''

WATER_CODE = '''
struct FSgWaves
{
	// Slopes of one layer. Each is turned by another angle, so the tiles never line up.
	float2 Layer(Texture2D Tex, SamplerState TexSampler, float2 P, float Size, float Turn, float2 Drift, float T)
	{
		float C = cos(Turn), S = sin(Turn);
		float2 Slope = Texture2DSample(Tex, TexSampler, float2(C * P.x - S * P.y, S * P.x + C * P.y) / Size + Drift * T / Size).rg - 0.5;
		return float2(C * Slope.x - S * Slope.y, S * Slope.x + C * Slope.y);
	}
};
FSgWaves Waves;
float2 P = World.xy * 0.01;
float Dist = length(World - Eye) * 0.01, Chop = 0.55 + 1.2 * Storm, Wide = Dist / (Dist + 1900.0);

// Pairs of unequal sizes: their sum repeats only after many kilometres.
float2 A = (Waves.Layer(Noise, NoiseSampler, P, 37.0, 0.4, float2(1.0, 0.7), Seconds) + Waves.Layer(Noise, NoiseSampler, P, 58.7, 2.2, float2(-0.6, 1.1), Seconds)) * 0.7;
float2 B = (Waves.Layer(Noise, NoiseSampler, P, 131.0, 1.7, float2(-1.7, 1.2), Seconds) + Waves.Layer(Noise, NoiseSampler, P, 211.3, 3.6, float2(1.3, 1.9), Seconds)) * 0.7;
float2 C = Waves.Layer(Noise, NoiseSampler, P, 577.0, 2.9, float2(2.0, -1.0), Seconds);
float2 G = Waves.Layer(Noise, NoiseSampler, P, 6100.0, 5.1, float2(3.0, 2.0), Seconds), E = Waves.Layer(Noise, NoiseSampler, P, 9700.0, 0.9, float2(-2.0, 3.0), Seconds);
float Lanes = clamp(0.5 + (G.x + E.y) * 1.6, 0.0, 1.0); // streaks of wind

float Crest = smoothstep(0.80 - 0.20 * Storm, 1.0, Texture2DSample(Noise, NoiseSampler, P / 53.0 + A * 0.3).r) * smoothstep(0.35, 0.8, Lanes + 0.4 * Storm) * (1.0 - Wide);
float Foam = saturate(Crest * (0.45 + 0.6 * Storm));
OutNormal = normalize(float3((A * 0.46 * exp(-Dist / 520.0) + B * 0.42 * exp(-Dist / 1500.0) + C * 0.20 * exp(-Dist / 2600.0)) * Chop, 1.0));
OutRough = lerp(lerp(0.22, 0.44, Wide), 0.8, Foam);
return lerp(Water * 0.55 * (0.75 + 0.55 * Lanes), float3(0.62, 0.66, 0.66), Foam);
'''

SKY_DOME_CODE = SKY_CODE + '''
float3 D = -normalize(ToEye), C = Sky.Look(SkyMap, SkyMapSampler, D);
if (Outdoors < 0.5)
{
	return Fog;
}
float S = dot(D, SunDir);
C += Sun * (smoothstep(0.99990, 0.99996, S) * 30.0 + smoothstep(0.9990, 1.0, S) * 0.8) * Clear * SunPower;
if (Night > 0.01 && D.z > 0.0) // stars
{
	float3 G = D * 190.0, Cell = floor(G);
	float H = frac(sin(dot(Cell, float3(12.99, 78.23, 37.72))) * 43758.55);
	C += float3(0.85, 0.92, 1.0) * step(0.9965, H) * smoothstep(0.55, 0.0, length(frac(G) - 0.5)) * Night * smoothstep(0.02, 0.3, D.z) * Clear * 1.6;
}
// High ice cloud
float2 Q = D.xy / (max(D.z, 0.0) + 0.10);
float Ice = Texture2DSampleLevel(Noise, NoiseSampler, Q * float2(0.045, 0.16) + Seconds * 0.0006, 0.0).g * 0.7 + Texture2DSampleLevel(Noise, NoiseSampler, Q * float2(0.13, 0.31), 0.0).r * 0.4;
return lerp(C, lerp(Horizon, Sun, 0.5) * (0.35 + 0.8 * SunPower), smoothstep(0.52, 0.95, Ice) * 0.42 * smoothstep(0.015, 0.22, D.z) * (1.0 - Storm));
'''

# The deck is a flat sheet that the vertex shader lifts into waves.
CLOUD_LIFT_CODE = '''
float2 W = World.xy * 0.01;
float H = Texture2DSampleLevel(Noise, NoiseSampler, W / 9100.0 + Seconds * 0.0004, 0.0).g * 0.65 + Texture2DSampleLevel(Noise, NoiseSampler, W / 2600.0, 0.0).r * 0.35;
return float3(0.0, 0.0, (H - 0.5) * Swell * 100.0);
'''

CLOUD_CODE = '''
struct FSgDeck
{
	float Height(Texture2D Tex, SamplerState TexSampler, float2 W, float T)
	{
		float B = 1.0 - abs(Texture2DSample(Tex, TexSampler, W.yx / 1330.0).g * 2.0 - 1.0);
		return Texture2DSample(Tex, TexSampler, W / 9100.0 + T * 0.0004).g * 0.65 + Texture2DSample(Tex, TexSampler, W / 2600.0).r * 0.35 + (B * B - 0.4) * 0.13 + (Texture2DSample(Tex, TexSampler, W / 470.0).r - 0.5) * 0.09;
	}
};
FSgDeck Deck;
float2 W = World.xy * 0.01;
float Dist = length(World - Eye) * 0.01, E = 60.0 + Dist * 0.01;
float H = Deck.Height(Noise, NoiseSampler, W, Seconds);
float Dx = Deck.Height(Noise, NoiseSampler, W + float2(E, 0.0), Seconds) - H, Dy = Deck.Height(Noise, NoiseSampler, W + float2(0.0, E), Seconds) - H;
float3 N = normalize(float3(-float2(Dx, Dy) * Swell / E, 1.0)), C;
if (Below > 0.5)
{
	float K = smoothstep(0.30, 0.75, H);
	C = lerp(Zenith * 0.75, Horizon * 0.95, K) * (0.65 + 0.45 * SunPower) + Sun * SunPower * 0.08 + float3(0.6, 0.7, 0.95) * Lightning * (0.4 + 0.9 * Texture2DSample(Noise, NoiseSampler, W / 5200.0 + 0.3).b);
}
else
{
	float Light = clamp(dot(N, SunDir) * 0.95 + 0.22, 0.0, 1.0), Open = smoothstep(0.18, 0.72, H); // hollows stay blue
	C = lerp(Zenith, Horizon, 0.40 + 0.3 * Open) * (0.40 + 0.30 * Open) + Sun * SunPower * Light * lerp(0.44, 0.76, Open);
}
// Soft where it meets a mountain, and open around the camera on the way through.
OutOpacity = clamp((Behind - Here) * 0.01 / (90.0 + Here * 0.0002), 0.0, 1.0) * smoothstep(20.0, 260.0, Dist) * smoothstep(0.0, 0.12, H - (1.0 - Cover) * 1.4);
return C;
'''

EFFECT_CODE = '''
int Sprite = (int)(Shape.x + 0.001);
float Seed = frac(Shape.x), Add = Shape.y, R = length(At), A = 0.0;
float3 C = float3(RedGreen, BlueCover.x);
if (Sprite == 0) // smoke
{
	float N = Texture2DSampleLevel(Noise, NoiseSampler, At * 0.16 + Seed * 9.7, 0.0).r * 0.7 + Texture2DSampleLevel(Noise, NoiseSampler, At * 0.42 + Seed * 5.1, 0.0).g * 0.4;
	A = smoothstep(1.0, 0.30, R + (N - 0.55) * 1.0) * (1.0 - smoothstep(0.86, 1.0, R));
	C *= 0.75 + 0.5 * N;
}
else if (Sprite == 1) // glowing dot
{
	A = exp(-R * R * 5.0) * (1.0 - smoothstep(0.75, 1.0, R));
}
else if (Sprite == 2) // ring
{
	float D = (R - 0.84) * 13.0;
	A = exp(-D * D);
}
else if (Sprite == 3) // ribbon
{
	A = 1.0 - At.y * At.y;
	A *= A;
}
else if (Sprite == 4) // streak
{
	A = 1.0 - At.y * At.y;
	A *= A * smoothstep(-1.0, 0.6, At.x) * (1.0 - smoothstep(0.9, 1.0, At.x));
}
else if (Sprite == 5) // cloud
{
	float N = Texture2DSampleLevel(Noise, NoiseSampler, At * float2(0.17, 0.12) + Seed * 7.3, 0.0).g * 0.62 + Texture2DSampleLevel(Noise, NoiseSampler, At * float2(0.43, 0.33) + Seed * 3.9, 0.0).r * 0.42;
	A = smoothstep(0.98, 0.32, R + (N - 0.55) * 1.25) * (1.0 - smoothstep(0.82, 1.0, R));
	A = A * A * (3.0 - 2.0 * A);
	C *= 0.80 + 0.30 * clamp(At.y + (N - 0.5) * 1.6, -1.0, 1.0);
}
else // beam of light
{
	float U = At.x * 0.5 + 0.5, Width = lerp(0.05, 1.0, U);
	A = pow(max(1.0 - abs(At.y) / Width, 0.0), 1.5) * pow(max(1.0 - U, 0.0), 1.4);
}
float Soft = Sprite == 5 ? 220.0 : (Sprite == 0 ? 5.0 : 0.2);
A *= clamp((Behind - Here) * 0.01 / Soft, 0.0, 1.0) * clamp((Here * 0.01 - 0.6) / 1.5, 0.0, 1.0) * BlueCover.y;
if (Sprite != 5) // the core has already put clouds into the haze
{
	float F = 1.0 - exp(-length(World - Eye) * 0.01 / Haze);
	C = lerp(C, Fog * (1.0 - Add), F * (1.0 - 0.6 * Add));
}
OutOpacity = saturate(A * (1.0 - Add));
return C * A;
'''

FLAME_CODE = '''
float3 L = Local * 0.01;
float N = Texture2DSampleLevel(Noise, NoiseSampler, float2(L.x * 0.7 + Seconds * 3.0, L.y + L.z), 0.0).r;
float Rim = pow(max(abs(dot(normalize(WorldNormal), normalize(ToEye))), 0.0001), 0.8);
return Paint * Paint * Kind.x * Cover * Glow * Rim * (0.75 + 0.5 * N);
'''


# ---- Building ---------------------------------------------------------------------------------------

class Builder:
	"""One material: fetches each input once, then wires Custom nodes to the outputs."""

	def __init__(self, name, textures, **settings):
		path = '{}/{}'.format(FOLDER, name)
		assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
		if assets.does_asset_exist(path):
			self.material = assets.load_asset(path)
			unreal.MaterialEditingLibrary.delete_all_material_expressions(self.material)
		else:
			tools = unreal.AssetToolsHelpers.get_asset_tools()
			self.material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
		if not self.material:
			raise RuntimeError('could not create ' + path)
		for key, value in settings.items():
			self.material.set_editor_property(key, value)
		self.name = name
		self.textures = textures
		self.fetched = {}

	def node(self, kind, column, **properties):
		node = unreal.MaterialEditingLibrary.create_material_expression(self.material, kind, column * 320 - 1280, len(self.fetched) * 110)
		if not node:
			raise RuntimeError('{}: could not add {}'.format(self.name, kind))
		for key, value in properties.items():
			# Every announced change recompiles the unfinished material. Only new outputs have to be announced.
			quiet = key != 'additional_outputs'
			node.set_editor_property(key, value, unreal.PropertyAccessChangeNotifyMode.NEVER if quiet else unreal.PropertyAccessChangeNotifyMode.DEFAULT)
		return node

	def wire(self, source, target, pin=''):
		node, output = source
		if not unreal.MaterialEditingLibrary.connect_material_expressions(node, output, target, pin):
			raise RuntimeError('{}: could not connect {}'.format(self.name, pin or output or 'nodes'))

	def fetch(self, name):
		"""The node output that feeds a shader input, made on first use."""
		if name not in self.fetched:
			self.fetched[name] = self.make(name)
		return self.fetched[name]

	def make(self, name):
		scalar = {'Glow': 1.0, 'Flash': 0.0, 'Night': 0.0, 'Storm': 0.0, 'Lightning': 0.0, 'SunPower': 1.0, 'Clear': 1.0, 'Outdoors': 1.0, 'Swell': 520.0, 'Below': 0.0, 'Cover': 1.0, 'Haze': 30000.0, 'Shore': -1000000.0}
		vector = {'SunDir': (0.5, 0.3, 0.8), 'Sun': (1.0, 0.9, 0.75), 'Zenith': (0.1, 0.25, 0.5), 'Horizon': (0.6, 0.7, 0.8), 'Fog': (0.6, 0.65, 0.7), 'Water': (0.02, 0.09, 0.11), 'Daylight': (0.1, 0.1, 0.1), 'ReliefBox': (1.0e9, 1.0e9, 1.0, 1.0)}
		for k in range(4):
			vector['LayerA%d' % k] = (0.5, 0.42, 0.3, 0.9)  # with the roughness
			vector['LayerB%d' % k] = (0.4, 0.34, 0.25, 0.0)  # with the style
		uv = {'Coat': 0, 'Kind': 1, 'At': 0, 'RedGreen': 1, 'BlueCover': 2, 'Shape': 3}
		if name in scalar:
			return self.node(unreal.MaterialExpressionScalarParameter, 0, parameter_name=name, default_value=scalar[name]), ''
		if name in vector:
			return self.node(unreal.MaterialExpressionVectorParameter, 0, parameter_name=name, default_value=unreal.LinearColor(*(vector[name] + (0.0,))[:4])), ''
		if name.endswith('W') and name[:-1] in vector:  # the fourth number
			return self.fetch(name[:-1])[0], 'A'
		if name in uv:
			return self.node(unreal.MaterialExpressionTextureCoordinate, 0, coordinate_index=uv[name]), ''
		if name in self.textures:
			return self.node(unreal.MaterialExpressionTextureObjectParameter, 0, parameter_name=name, texture=self.textures[name], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), ''
		if name == 'Paint':
			return self.node(unreal.MaterialExpressionVertexColor, 0), ''
		if name == 'Coverage':
			return self.fetch('Paint')[0], 'A'
		if name == 'WorldNormal':
			return self.node(unreal.MaterialExpressionVertexNormalWS, 0), ''
		if name == 'ToEye':
			return self.node(unreal.MaterialExpressionCameraVectorWS, 0), ''
		if name == 'Seconds':
			return self.node(unreal.MaterialExpressionTime, 0), ''
		if name == 'Behind':
			return self.node(unreal.MaterialExpressionSceneDepth, 0), ''
		if name == 'Here':
			return self.node(unreal.MaterialExpressionPixelDepth, 0), ''
		if name == 'Position':
			return self.node(unreal.MaterialExpressionWorldPosition, 0), ''
		if name == 'FlatPosition':  # before the vertex shader moves it
			return self.node(unreal.MaterialExpressionWorldPosition, 0, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS), ''
		if name == 'CameraPosition':
			return self.node(unreal.MaterialExpressionCameraPositionWS, 0), ''
		if name in ('World', 'FlatWorld', 'Eye'):  # large coordinates, cut down to plain floats
			node = self.node(unreal.MaterialExpressionTruncateLWC, 1)
			self.wire(self.fetch({'World': 'Position', 'FlatWorld': 'FlatPosition', 'Eye': 'CameraPosition'}[name]), node)
			return node, ''
		if name == 'Local':
			node = self.node(unreal.MaterialExpressionTransformPosition, 1, transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD, transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
			self.wire(self.fetch('Position'), node)
			return node, ''
		if name == 'LocalEye':  # the camera, as the model sees it
			node = self.node(unreal.MaterialExpressionTransformPosition, 1, transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD, transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
			self.wire(self.fetch('CameraPosition'), node)
			return node, ''
		if name == 'LocalNormal':
			node = self.node(unreal.MaterialExpressionTransform, 1, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
			self.wire(self.fetch('WorldNormal'), node)
			return node, ''
		raise KeyError(name)

	def code(self, description, text, inputs, main, others=()):
		"""A Custom node. inputs: names used by the code, or (name in the code, name to fetch).
		main and others: (material property, output type), the latter with the name used by the code in front."""
		pairs = [(i, i) if isinstance(i, str) else i for i in inputs]
		pins = []
		for pin, _ in pairs:
			item = unreal.CustomInput()
			item.set_editor_property('input_name', pin)
			pins.append(item)
		outputs = []
		for name, _, kind in others:
			item = unreal.CustomOutput()
			item.set_editor_property('output_name', name)
			item.set_editor_property('output_type', kind)
			outputs.append(item)
		node = self.node(unreal.MaterialExpressionCustom, 3, description=description, code=text.strip() + '\n', output_type=main[1], inputs=pins, additional_outputs=outputs)
		for pin, source in pairs:
			self.wire(self.fetch(source), node, pin)
		for output, target in [('', main[0])] + [(name, target) for name, target, _ in others]:  # no name: the first
			if not unreal.MaterialEditingLibrary.connect_material_property(node, output, target):
				raise RuntimeError('{}: could not connect output {}'.format(self.name, output or 'number one'))

	def finish(self, stamp):
		assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
		unreal.MaterialEditingLibrary.recompile_material(self.material)
		assets.set_metadata_tag(self.material, STAMP, stamp)
		if not assets.save_loaded_asset(self.material, False):
			raise RuntimeError('could not save ' + self.name)


def import_picture(name):
	"""Art/<name>.png as the texture T_Sg<name>."""
	source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Art', name + '.png')
	if not os.path.isfile(source):
		raise RuntimeError('missing ' + source)
	task = unreal.AssetImportTask()
	for key, value in dict(filename=source, destination_path=FOLDER, destination_name='T_Sg' + name, automated=True, replace_existing=True, save=False).items():
		task.set_editor_property(key, value)
	unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
	assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
	texture = assets.load_asset(FOLDER + '/T_Sg' + name)
	if not texture:
		raise RuntimeError('could not import ' + source)
	texture.set_editor_property('srgb', False)  # plain numbers, not colours
	texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
	assets.save_loaded_asset(texture, False)
	return texture



def stamp():
	"""Changes whenever this file does."""
	with open(os.path.abspath(__file__), 'rb') as f:
		return hashlib.sha1(f.read().replace(b'\r\n', b'\n')).hexdigest()[:12]


def build():
	mark = stamp()
	one, three = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
	to = unreal.MaterialProperty
	unlit, lit = unreal.MaterialShadingModel.MSM_UNLIT, unreal.MaterialShadingModel.MSM_DEFAULT_LIT
	with unreal.ScopedSlowTask(9, 'Building the materials of SALTGLASS') as work:
		work.make_dialog()

		work.enter_progress_frame(1)
		noise, patterns = import_picture('Noise'), import_picture('Ground')
		plain = {'Noise': noise}
		# The game puts its own pictures in place of the last two (SgDirector.cpp).
		sky, ground = dict(plain, SkyMap=noise), dict(plain, Patterns=patterns, Relief=noise)

		work.enter_progress_frame(1)
		m = Builder('M_SgSurface', plain, shading_model=lit)
		m.code('Metal and walls', SURFACE_CODE, ['World', 'Eye', 'Local', 'LocalEye', 'LocalNormal', 'Paint', 'Coat', 'Kind', 'Glow', 'Flash', 'Night', 'Daylight', 'Noise'],
			(to.MP_BASE_COLOR, three), [('OutMetal', to.MP_METALLIC, one), ('OutRough', to.MP_ROUGHNESS, one), ('OutShine', to.MP_EMISSIVE_COLOR, three)])
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgGlass', plain, shading_model=lit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
		m.code('Canopy', GLASS_CODE, ['WorldNormal', 'ToEye', 'Paint'],
			(to.MP_BASE_COLOR, three), [('OutRough', to.MP_ROUGHNESS, one), ('OutOpacity', to.MP_OPACITY, one)])
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgGround', ground, shading_model=lit, tangent_space_normal=False)
		m.code('Ground', GROUND_CODE, ['World', 'Eye', 'WorldNormal', ('Weights', 'Paint'), ('Weight3', 'Coverage'), 'ReliefBox', 'ReliefBoxW', 'Shore', 'Patterns', 'Relief', 'Noise'] + ['Layer%s%d%s' % (s, k, w) for s in 'AB' for k in range(4) for w in ('', 'W')],
			(to.MP_BASE_COLOR, three), [('OutMetal', to.MP_METALLIC, one), ('OutRough', to.MP_ROUGHNESS, one), ('OutNormal', to.MP_NORMAL, three)])
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgWater', plain, shading_model=lit, tangent_space_normal=False)
		m.code('Sea', WATER_CODE, ['World', 'Eye', 'Seconds', 'Storm', 'Water', 'Noise'],
			(to.MP_BASE_COLOR, three), [('OutRough', to.MP_ROUGHNESS, one), ('OutNormal', to.MP_NORMAL, three)])
		quarter = m.node(unreal.MaterialExpressionConstant, 3, r=0.25)  # water reflects 2 %, half of what plastic does
		if not unreal.MaterialEditingLibrary.connect_material_property(quarter, '', to.MP_SPECULAR):
			raise RuntimeError('M_SgWater: could not connect the specular level')
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgSky', sky, shading_model=unlit, two_sided=True, is_sky=True)
		m.code('Sky', SKY_DOME_CODE, ['SunDir', 'Sun', 'Horizon', 'Fog', 'SunPower', 'Storm', 'Lightning', 'SkyMap', 'ToEye', 'Seconds', 'Night', 'Clear', 'Outdoors', 'Noise'], (to.MP_EMISSIVE_COLOR, three))
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgClouds', plain, shading_model=unlit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, compute_fog_per_pixel=True)
		m.code('Cloud deck', CLOUD_CODE, ['World', 'Eye', 'Seconds', 'SunDir', 'Sun', 'Zenith', 'Horizon', 'SunPower', 'Lightning', 'Below', 'Swell', 'Cover', 'Behind', 'Here', 'Noise'],
			(to.MP_EMISSIVE_COLOR, three), [('OutOpacity', to.MP_OPACITY, one)])
		m.code('Waves of the deck', CLOUD_LIFT_CODE, [('World', 'FlatWorld'), 'Seconds', 'Swell', 'Noise'], (to.MP_WORLD_POSITION_OFFSET, three))
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgEffects', plain, shading_model=unlit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_ALPHA_COMPOSITE, use_translucency_vertex_fog=False, enable_responsive_aa=True)
		m.code('Sprites', EFFECT_CODE, ['World', 'Eye', 'At', 'RedGreen', 'BlueCover', 'Shape', 'Fog', 'Haze', 'Behind', 'Here', 'Noise'],
			(to.MP_EMISSIVE_COLOR, three), [('OutOpacity', to.MP_OPACITY, one)])
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgFlame', plain, shading_model=unlit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_ADDITIVE)
		m.code('Exhaust', FLAME_CODE, ['Local', 'WorldNormal', 'ToEye', 'Paint', ('Cover', 'Coverage'), 'Kind', 'Glow', 'Seconds', 'Noise'], (to.MP_EMISSIVE_COLOR, three))
		m.finish(mark)
	unreal.log('SALTGLASS: the materials are ready.')


def outdated():
	assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
	mark = stamp()
	for name in ('M_SgSurface', 'M_SgGlass', 'M_SgGround', 'M_SgWater', 'M_SgSky', 'M_SgClouds', 'M_SgEffects', 'M_SgFlame'):
		path = '{}/{}'.format(FOLDER, name)
		if not assets.does_asset_exist(path) or assets.get_metadata_tag(assets.load_asset(path), STAMP) != mark:
			return True
	return False


if __name__ == '__main__':
	build()
