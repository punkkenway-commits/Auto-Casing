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

# The colour of the sky by direction. Fog and reflections use the same light, so the horizon has no seam.
SKY_CODE = '''
struct FSgSky
{
	float3 SunDir, Sun, Zenith, Horizon, Fog;
	float SunPower, Storm, Lightning;
	float3 Look(float3 D)
	{
		float H = max(D.z, 0.0);
		float3 C = lerp(Horizon, Zenith, 1.0 - exp(-H * 3.6));
		C = lerp(Fog, C, smoothstep(-0.03, 0.12, D.z));
		float S = max(dot(D, SunDir), 0.0);
		C += Sun * SunPower * (pow(S, 5.0) * 0.16 + pow(S, 48.0) * 0.30) * (1.0 - 0.8 * Storm);
		return C + float3(0.55, 0.65, 0.85) * Lightning * (0.35 + 0.65 * H);
	}
};
FSgSky Sky;
Sky.SunDir = SunDir; Sky.Sun = Sun; Sky.Zenith = Zenith; Sky.Horizon = Horizon; Sky.Fog = Fog;
Sky.SunPower = SunPower; Sky.Storm = Storm; Sky.Lightning = Lightning;
'''

# Everything solid: ground, salt, plated metal and walls with windows, told apart by Kind.y.
SURFACE_CODE = '''
float3 P = World * 0.01, L = Local * 0.01, Base = Paint * Paint, N = normalize(WorldNormal);
float Dist = length(World - Eye) * 0.01, Metal = Coat.x, Rough = max(Coat.y, 0.06), Brine = 0.0;
float3 Shine = Base * Kind.x * Glow;
int Detail = (int)(Kind.y + 0.5);

if (Detail == 3 || Detail == 4) // ground, salt
{
	float Cliff = Detail == 3 ? smoothstep(0.82, 0.60, N.z) : 0.0;
	float Run = (P.x - P.y) * 0.7;
	float2 Wall = float2(Run, P.z);
	float4 A = lerp(Texture2DSample(Noise, NoiseSampler, P.xy / 61.0), Texture2DSample(Noise, NoiseSampler, Wall / 61.0), Cliff);
	float4 B = Texture2DSample(Noise, NoiseSampler, P.xy / 730.0);
	float4 C = lerp(Texture2DSample(Noise, NoiseSampler, P.xy / 11.0), Texture2DSample(Noise, NoiseSampler, Wall / 11.0), Cliff);
	float K = 1.0 - smoothstep(300.0, 5000.0, Dist);
	if (Detail == 3)
	{
		// Bedding planes bend gently; warm rock shows them, snow and grass hardly.
		float Warm = clamp((Base.r - Base.b) * 4.0, 0.12, 1.0);
		float Bed = P.z + (Texture2DSample(Noise, NoiseSampler, P.xy / 3100.0).g - 0.5) * 160.0 + (B.r - 0.5) * 22.0;
		float Strata = Texture2DSample(Noise, NoiseSampler, float2(0.31, Bed / 420.0)).r * 0.6 + Texture2DSample(Noise, NoiseSampler, float2(0.77 + Run / 90000.0, Bed / 130.0)).r * 0.4;
		float Gully = Texture2DSample(Noise, NoiseSampler, float2(Run / 260.0, P.z / 2600.0)).g;
		Base *= lerp(1.0, 0.70 + 0.60 * A.r, 0.65 * K) * (0.74 + 0.52 * B.g) * lerp(1.0, 0.78 + 0.44 * C.r, 1.0 - smoothstep(60.0, 700.0, Dist));
		Base *= lerp(1.0, (0.72 + 0.56 * Strata) * (0.88 + 0.24 * Gully), Cliff * Warm);
		// Bumps follow the surface: along the ground, or along and up a wall.
		float2 Step = float2(0.006, 0.0);
		float BumpX = A.r - lerp(Texture2DSample(Noise, NoiseSampler, P.xy / 61.0 + Step).r, Texture2DSample(Noise, NoiseSampler, Wall / 61.0 + Step).r, Cliff);
		float BumpY = A.r - lerp(Texture2DSample(Noise, NoiseSampler, P.xy / 61.0 + Step.yx).r, Texture2DSample(Noise, NoiseSampler, Wall / 61.0 + Step.yx).r, Cliff);
		float3 Along = normalize(lerp(float3(1.0, 0.0, 0.0), float3(0.7, -0.7, 0.0), Cliff)), Across = lerp(float3(0.0, 1.0, 0.0), float3(0.0, 0.0, 1.0), Cliff);
		N = normalize(N + (Along * BumpX + Across * BumpY) * 3.6 * K);
	}
	else
	{
		// Dry crust in cells with raised edges; brine stands in the low places.
		float Cells = abs(Texture2DSample(Noise, NoiseSampler, P.xy / 240.0).b - 0.5) * 2.0, Ridge = 1.0 - smoothstep(0.02, 0.11, Cells);
		float Big = Texture2DSample(Noise, NoiseSampler, P.yx / 5300.0).g;
		Brine = smoothstep(0.38, 0.60, Big + (B.r - 0.5) * 0.35) * (1.0 - 0.8 * Ridge * K);
		Base *= (0.50 + 0.16 * B.g) * (1.0 + 0.35 * Ridge * K) * lerp(1.0, 0.36, Brine);
		Rough = lerp(0.62, 0.10, Brine);
		N = normalize(N + float3(A.r - 0.5, C.r - 0.5, 0.0) * 0.010 * K * (1.0 - 0.7 * Brine));
	}
}
else if (Detail == 1) // plated metal
{
	float3 Q = abs(frac(L * float3(0.62, 0.9, 0.9)) - 0.5), W = fwidth(L) * 1.2 + 0.012;
	float Seam = smoothstep(0.0, W.x, 0.5 - Q.x), Clear = 1.0 - smoothstep(20.0, 130.0, Dist);
	Base *= lerp(1.0, 0.72 + 0.28 * Seam, Clear * 0.8) * (0.93 + 0.14 * Texture2DSample(Noise, NoiseSampler, L.xy * 0.13 + L.z * 0.1).g);
	Rough = clamp(Rough + (Texture2DSample(Noise, NoiseSampler, L.xz * 0.21).r - 0.5) * 0.18, 0.08, 1.0);
}
else if (Detail == 2 && abs(LocalNormal.z) < 0.5) // walls with windows
{
	float2 U = (abs(LocalNormal.x) > abs(LocalNormal.y) ? L.yz : L.xz) / float2(3.4, 3.8), F = frac(U);
	float2 Room = floor(U) + floor(Paint.rg * 90.0);
	float Pane = step(0.22, F.x) * step(F.x, 0.80) * step(0.28, F.y) * step(F.y, 0.78);
	float Lit = step(0.52, frac(sin(dot(Room, float2(12.9898, 78.233))) * 43758.5453));
	float Away = smoothstep(900.0, 3500.0, Dist);
	Pane = lerp(Pane, 0.30, Away);
	Lit = lerp(Lit, 0.45, Away);
	Base = lerp(Base, float3(0.03, 0.05, 0.06), Pane * 0.8);
	Rough = lerp(Rough, 0.12, Pane);
	Shine += float3(1.0, 0.66, 0.30) * Pane * Lit * (0.05 + 1.5 * Night);
}

// Standing brine mirrors far more light than a dielectric may, so part of it counts as metal of the same colour.
float Mirror = 0.7 * Brine;
OutMetal = max(Metal, Mirror);
OutRough = Rough;
OutNormal = N;
OutShine = lerp(Shine, float3(2.4, 1.5, 0.8), Flash * 0.65); // struck a moment ago
return saturate(Base / (1.0 - Mirror)) * (1.0 - 0.65 * Flash);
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
OutRough = lerp(lerp(0.14, 0.32, Wide), 0.8, Foam);
return lerp(Water * 0.55 * (0.75 + 0.55 * Lanes), float3(0.62, 0.66, 0.66), Foam);
'''

SKY_DOME_CODE = SKY_CODE + '''
float3 D = -normalize(ToEye), C = Sky.Look(D);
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

	def __init__(self, name, texture, **settings):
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
		self.texture = texture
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
		scalar = {'Glow': 1.0, 'Flash': 0.0, 'Night': 0.0, 'Storm': 0.0, 'Lightning': 0.0, 'SunPower': 1.0, 'Clear': 1.0, 'Outdoors': 1.0, 'Swell': 520.0, 'Below': 0.0, 'Cover': 1.0, 'Haze': 30000.0}
		vector = {'SunDir': (0.5, 0.3, 0.8), 'Sun': (1.0, 0.9, 0.75), 'Zenith': (0.1, 0.25, 0.5), 'Horizon': (0.6, 0.7, 0.8), 'Fog': (0.6, 0.65, 0.7), 'Water': (0.02, 0.09, 0.11)}
		uv = {'Coat': 0, 'Kind': 1, 'At': 0, 'RedGreen': 1, 'BlueCover': 2, 'Shape': 3}
		if name in scalar:
			return self.node(unreal.MaterialExpressionScalarParameter, 0, parameter_name=name, default_value=scalar[name]), ''
		if name in vector:
			return self.node(unreal.MaterialExpressionVectorParameter, 0, parameter_name=name, default_value=unreal.LinearColor(*vector[name], 0.0)), ''
		if name in uv:
			return self.node(unreal.MaterialExpressionTextureCoordinate, 0, coordinate_index=uv[name]), ''
		if name == 'Noise':
			return self.node(unreal.MaterialExpressionTextureObjectParameter, 0, parameter_name=name, texture=self.texture, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), ''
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


def import_noise():
	source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Art', 'Noise.png')
	if not os.path.isfile(source):
		raise RuntimeError('missing ' + source)
	task = unreal.AssetImportTask()
	for key, value in dict(filename=source, destination_path=FOLDER, destination_name='T_SgNoise', automated=True, replace_existing=True, save=False).items():
		task.set_editor_property(key, value)
	unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
	assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
	texture = assets.load_asset(FOLDER + '/T_SgNoise')
	if not texture:
		raise RuntimeError('could not import ' + source)
	texture.set_editor_property('srgb', False)  # plain numbers, not colours
	texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
	assets.save_loaded_asset(texture, False)
	return texture


SKY_INPUTS = ['SunDir', 'Sun', 'Zenith', 'Horizon', 'Fog', 'SunPower', 'Storm', 'Lightning']


def stamp():
	"""Changes whenever this file does."""
	with open(os.path.abspath(__file__), 'rb') as f:
		return hashlib.sha1(f.read().replace(b'\r\n', b'\n')).hexdigest()[:12]


def build():
	mark = stamp()
	one, three = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
	to = unreal.MaterialProperty
	unlit, lit = unreal.MaterialShadingModel.MSM_UNLIT, unreal.MaterialShadingModel.MSM_DEFAULT_LIT
	with unreal.ScopedSlowTask(7, 'Building the materials of SALTGLASS') as work:
		work.make_dialog()

		work.enter_progress_frame(1)
		noise = import_noise()

		work.enter_progress_frame(1)
		m = Builder('M_SgSurface', noise, shading_model=lit, tangent_space_normal=False)
		m.code('Ground, metal and walls', SURFACE_CODE, ['World', 'Eye', 'Local', 'WorldNormal', 'LocalNormal', 'Paint', 'Coat', 'Kind', 'Glow', 'Flash', 'Night', 'Noise'],
			(to.MP_BASE_COLOR, three), [('OutMetal', to.MP_METALLIC, one), ('OutRough', to.MP_ROUGHNESS, one), ('OutNormal', to.MP_NORMAL, three), ('OutShine', to.MP_EMISSIVE_COLOR, three)])
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgWater', noise, shading_model=lit, tangent_space_normal=False)
		m.code('Sea', WATER_CODE, ['World', 'Eye', 'Seconds', 'Storm', 'Water', 'Noise'],
			(to.MP_BASE_COLOR, three), [('OutRough', to.MP_ROUGHNESS, one), ('OutNormal', to.MP_NORMAL, three)])
		quarter = m.node(unreal.MaterialExpressionConstant, 3, r=0.25)  # water reflects 2 %, half of what plastic does
		if not unreal.MaterialEditingLibrary.connect_material_property(quarter, '', to.MP_SPECULAR):
			raise RuntimeError('M_SgWater: could not connect the specular level')
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgSky', noise, shading_model=unlit, two_sided=True, is_sky=True)
		m.code('Sky', SKY_DOME_CODE, SKY_INPUTS + ['ToEye', 'Seconds', 'Night', 'Clear', 'Outdoors', 'Noise'], (to.MP_EMISSIVE_COLOR, three))
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgClouds', noise, shading_model=unlit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, compute_fog_per_pixel=True)
		m.code('Cloud deck', CLOUD_CODE, ['World', 'Eye', 'Seconds', 'SunDir', 'Sun', 'Zenith', 'Horizon', 'SunPower', 'Lightning', 'Below', 'Swell', 'Cover', 'Behind', 'Here', 'Noise'],
			(to.MP_EMISSIVE_COLOR, three), [('OutOpacity', to.MP_OPACITY, one)])
		m.code('Waves of the deck', CLOUD_LIFT_CODE, [('World', 'FlatWorld'), 'Seconds', 'Swell', 'Noise'], (to.MP_WORLD_POSITION_OFFSET, three))
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgEffects', noise, shading_model=unlit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_ALPHA_COMPOSITE, use_translucency_vertex_fog=False, enable_responsive_aa=True)
		m.code('Sprites', EFFECT_CODE, ['World', 'Eye', 'At', 'RedGreen', 'BlueCover', 'Shape', 'Fog', 'Haze', 'Behind', 'Here', 'Noise'],
			(to.MP_EMISSIVE_COLOR, three), [('OutOpacity', to.MP_OPACITY, one)])
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgFlame', noise, shading_model=unlit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_ADDITIVE)
		m.code('Exhaust', FLAME_CODE, ['Local', 'WorldNormal', 'ToEye', 'Paint', ('Cover', 'Coverage'), 'Kind', 'Glow', 'Seconds', 'Noise'], (to.MP_EMISSIVE_COLOR, three))
		m.finish(mark)
	unreal.log('SALTGLASS: the materials are ready.')


def outdated():
	assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
	mark = stamp()
	for name in ('M_SgSurface', 'M_SgWater', 'M_SgSky', 'M_SgClouds', 'M_SgEffects', 'M_SgFlame'):
		path = '{}/{}'.format(FOLDER, name)
		if not assets.does_asset_exist(path) or assets.get_metadata_tag(assets.load_asset(path), STAMP) != mark:
			return True
	return False


if __name__ == '__main__':
	build()
