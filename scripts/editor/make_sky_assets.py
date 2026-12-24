"""Makes what UDASkyShowComponent draws the sky with, in /Game/DarkAge/World/Sky:

  MPC_DA_Sky     values the game sets every frame and any material may read (snow, wet, seasons, wind, stars, moon...)
  M_DA_NightSky  the dome: Unreal's own atmosphere, with stars, the Milky Way, the moon's true phase and shooting stars behind it
  M_DA_Falling   rain streaks and snowflakes on rings around the eye

Safe to re-run. With the editor closed and this file copied to a path WITHOUT spaces:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/make_sky_assets.py"
"""
import unreal

HOME = "/Game/DarkAge/World/Sky"
SCALARS = {"Night": 0.0, "CloudCover": 0.15, "Lightning": 0.0, "Snow": 0.0, "Wet": 0.0, "Wind": 0.1}
VECTORS = {"StarX": (1, 0, 0, 0), "StarY": (0, 1, 0, 0), "StarZ": (0, 0, 1, 0), "SunDirection": (0, 0, 1, 1), "MoonDirection": (0, 0, -1, 1),
           "Meteor0From": (0, 0, 1, 0), "Meteor0To": (0, 0, 1, 0), "Meteor1From": (0, 0, 1, 0), "Meteor1To": (0, 0, 1, 0), "Seasons": (0, 1, 0, 0)}

HASH = """
struct F {
  float3 h3(float3 p) { p = frac(p * float3(.1031, .1030, .0973)); p += dot(p, p.yxz + 33.33); return frac((p.xxy + p.yxx) * p.zyx); }
  float h1(float3 p) { p = frac(p * .1031); p += dot(p, p.zyx + 31.32); return frac((p.x + p.y) * p.z); }
  float noise(float3 x) {
    float3 i = floor(x), f = frac(x); f = f * f * (3 - 2 * f);
    return lerp(lerp(lerp(h1(i), h1(i + float3(1,0,0)), f.x), lerp(h1(i + float3(0,1,0)), h1(i + float3(1,1,0)), f.x), f.y),
                lerp(lerp(h1(i + float3(0,0,1)), h1(i + float3(1,0,1)), f.x), lerp(h1(i + float3(0,1,1)), h1(i + float3(1,1,1)), f.x), f.y), f.z); }
  float cloudy(float3 x) { return noise(x) * .5 + noise(x * 2.03) * .25 + noise(x * 4.1) * .125 + noise(x * 8.2) * .0625; }
  float3 layer(float3 s, float cells, float share, float size, float t) {
    float3 q = s * cells, id = floor(q), r = h3(id + 17.0);
    float3 at = normalize(id + .5 + (r - .5) * .6);
    float far = length(s - at), lit = step(h1(id + 5.0), share);
    float bright = pow(r.x, 8.0) * 3.0 + .07;
    float twinkle = .8 + .2 * sin(t * (3 + 5 * r.y) + r.z * 40);
    float3 hue = lerp(float3(1, .78, .55), float3(.65, .8, 1), r.z);
    return hue * lit * bright * twinkle * exp(-(far * far) / (size * size)); }
  float3 streak(float3 d, float4 from, float4 to) {
    if (from.w <= 0) return 0;
    float3 head = normalize(lerp(from.xyz, to.xyz, to.w)), tail = normalize(lerp(from.xyz, to.xyz, saturate(to.w - .35)));
    float3 along = head - tail; float u = saturate(dot(d - tail, along) / max(dot(along, along), 1e-6));
    float off = length(d - (tail + along * u)), w = .0005 + .0011 * u;
    return float3(.85, .95, 1) * from.w * u * u * exp(-(off * off) / (w * w)) * 14; }
} f;
"""

SKY = HASH + """
float3 d = normalize(Dir);
float3 s = float3(dot(d, StarX.xyz), dot(d, StarY.xyz), dot(d, StarZ.xyz));
float up = saturate(d.z * 6.0);
float band = dot(s, normalize(float3(.48, -.62, .62)));
float milk = exp(-band * band * 22.0);
float dust = f.cloudy(s * 5.0 + 3.0);
float3 stars = f.layer(s, 70, .035, .0010, Time) * 1.2 + f.layer(s, 150, .025 + .08 * milk, .0008, Time) * .45;
float3 way = lerp(float3(.55, .62, .85), float3(.95, .8, .68), exp(-band * band * 90.0)) * milk * smoothstep(.28, .75, dust) * .045;

float3 m = normalize(MoonDirection.xyz), side = normalize(cross(m, float3(0, 0, 1)) + 1e-5), top = cross(side, m);
float2 p = float2(dot(d, side), dot(d, top)) / .021;
float rr = dot(p, p), disc = (dot(d, m) > 0) ? smoothstep(1.0, .94, rr) : 0;
float3 n = side * p.x + top * p.y - m * sqrt(saturate(1 - rr));
float day = saturate(dot(n, normalize(SunDirection.xyz)) * 4.0);
float seas = f.cloudy(float3(p * 2.1, 4.0)), pits = f.cloudy(float3(p * 9.0, 9.0));
float3 moon = float3(1, .97, .9) * (.45 + .75 * smoothstep(.62, .32, seas)) * (.8 + .4 * pits) * (day + .012) * disc * 1.6;
float halo = exp(-max(0, acos(clamp(dot(d, m), -1, 1)) - .021) * 26.0) * .05 * MoonDirection.w;

float moonwash = 1 - .45 * MoonDirection.w * saturate(m.z * 4);
float3 night = (stars + way) * moonwash * (1 - disc) + f.streak(d, Meteor0From, Meteor0To) + f.streak(d, Meteor1From, Meteor1To);
float3 back = (night * Night + (moon + halo * float3(.7, .8, 1)) * lerp(.18, 1, Night) * saturate(m.z * 20 + .5)) * up * Brightness;
return Air + Disk * (1 - Night) + back;
"""

FALL = HASH + """
float3 p = World - Eye;
float around = atan2(p.y, p.x) / 6.2831853 + .5;
float size = lerp(1.0, 2.2, saturate(Radius / 1900.0));
float lanes = floor(Radius * 1.6 / size), wide = max(.3, Radius * .0008) / (3.93 * size);
float lane = floor(around * lanes), across = frac(around * lanes) - .5;
float r = frac(sin(lane * 12.9898 + Radius) * 43758.5453), r2 = frac(sin(lane * 78.233 + Radius) * 24634.6345);
float fall = World.z / (150.0 * size) + Time * (6.0 + 2.0 * r) / size + r * 37.0;
float drop = step(frac(r2 * 7.0 + sin(floor(fall) * 39.425 + lane * 3.17) * 9571.31), Rain * .5) * smoothstep(.0, .3, frac(fall)) * smoothstep(.75, .3, frac(fall)) * smoothstep(wide, wide * .3, abs(across + (r2 - .5) * .7));
float cells = floor(Radius / (3.6 * size));
float drift = around * cells + sin(Time * .7 + World.z * .012 + Radius) * .6;
float2 g = float2(drift, World.z / (22.0 * size) + Time * 4.2 / size);
float2 id = floor(g), c = frac(g) - .5;
float2 at = (float2(f.h1(float3(id, 1)), f.h1(float3(id, 2))) - .5) * .6;
float2 flat_ = (c - at) * float2(22.6, 22.0);
float flake = step(f.h1(float3(id, 5)), Snow * .55) * smoothstep(1.5, .5, length(flat_));
float ends = smoothstep(.95, .55, abs(p.z) / (Radius * 2.4));
return saturate(drop * lerp(.10, .17, Rain) * step(.001, Rain) + flake * .6) * ends;
"""


def build():
    lib, assets, tools = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary, unreal.AssetToolsHelpers.get_asset_tools()
    bad = []

    path = HOME + "/MPC_DA_Sky"
    mpc = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset("MPC_DA_Sky", HOME, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    scalars, vectors = list(mpc.get_editor_property("scalar_parameters")), list(mpc.get_editor_property("vector_parameters"))
    have = {str(p.get_editor_property("parameter_name")) for p in scalars + vectors}
    for name, value in SCALARS.items():         # those already there keep their ids, which other materials refer to
        if name not in have:
            p = unreal.CollectionScalarParameter(); p.set_editor_property("parameter_name", name); p.set_editor_property("default_value", value); scalars.append(p)
    for name, value in VECTORS.items():
        if name not in have:
            p = unreal.CollectionVectorParameter(); p.set_editor_property("parameter_name", name); p.set_editor_property("default_value", unreal.LinearColor(*[float(v) for v in value])); vectors.append(p)
    mpc.set_editor_property("scalar_parameters", scalars)
    mpc.set_editor_property("vector_parameters", vectors)
    assets.save_asset(path, False)

    def material(name, **props):
        full = HOME + "/" + name
        mat = unreal.load_asset(full) if assets.does_asset_exist(full) else tools.create_asset(name, HOME, unreal.Material, unreal.MaterialFactoryNew())
        lib.delete_all_material_expressions(mat)
        for k, v in props.items():
            mat.set_editor_property(k, v)
        return mat

    def custom(mat, code, kind, inputs):
        """A shader node with these named inputs: name -> (expression, output pin)."""
        node = lib.create_material_expression(mat, unreal.MaterialExpressionCustom, -200, 0)
        node.set_editor_property("code", code)
        node.set_editor_property("output_type", kind)
        pins = []
        for name in inputs:
            pin = unreal.CustomInput(); pin.set_editor_property("input_name", name); pins.append(pin)
        node.set_editor_property("inputs", pins)
        for name, (source, out) in inputs.items():
            if not lib.connect_material_expressions(source, out, node, name):
                bad.append(mat.get_name() + "." + name)
        return node

    def make(mat, cls, y, **props):
        n = lib.create_material_expression(mat, cls, -700, y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def shared(mat, names):
        out = {}
        for i, name in enumerate(names):
            n = make(mat, unreal.MaterialExpressionCollectionParameter, 200 + 90 * i)
            n.set_editor_property("collection", mpc)
            n.set_editor_property("parameter_name", name)
            out[name] = (n, "")
        return out

    def finish(mat, node, prop):
        if not lib.connect_material_property(node, "", prop):
            bad.append("%s.%s" % (mat.get_name(), prop))
        lib.recompile_material(mat)
        assets.save_asset(mat.get_path_name().split(".")[0], False)

    sky = material("M_DA_NightSky", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, is_sky=True)
    camera = make(sky, unreal.MaterialExpressionCameraVectorWS, -300)
    look = make(sky, unreal.MaterialExpressionMultiply, -200, const_b=-1.0)
    lib.connect_material_expressions(camera, "", look, "A")
    inputs = {"Dir": (look, ""), "Air": (make(sky, unreal.MaterialExpressionSkyAtmosphereViewLuminance, -100), ""),
              "Disk": (make(sky, unreal.MaterialExpressionSkyAtmosphereLightDiskLuminance, 0), ""), "Time": (make(sky, unreal.MaterialExpressionTime, 100), ""),
              "Brightness": (make(sky, unreal.MaterialExpressionScalarParameter, 150, parameter_name="Brightness", default_value=1.0), "")}
    inputs.update(shared(sky, ["Night"] + [v for v in VECTORS if v != "Seasons"]))
    finish(sky, custom(sky, SKY, unreal.CustomMaterialOutputType.CMOT_FLOAT3, inputs), unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    falling = material("M_DA_Falling", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True,
                       translucency_pass=unreal.MaterialTranslucencyPass.MTP_AFTER_MOTION_BLUR)   # after the frames are blended: thin fast drops would be smeared away
    inputs = {"World": (make(falling, unreal.MaterialExpressionWorldPosition, -300), ""), "Eye": (make(falling, unreal.MaterialExpressionCameraPositionWS, -200), ""),
              "Time": (make(falling, unreal.MaterialExpressionTime, -100), "")}
    for i, name in enumerate(("Radius", "Rain", "Snow")):
        inputs[name] = (make(falling, unreal.MaterialExpressionScalarParameter, 60 * i, parameter_name=name, default_value=700.0 if name == "Radius" else 0.0), "")
    bright = custom(falling, "return lerp(lerp(float3(1.5, 1.6, 1.75), float3(.5, .55, .62), saturate(Rain * 3)), float3(.05, .06, .09), Night) + Lightning * float3(1.6, 1.8, 2.2);",
                    unreal.CustomMaterialOutputType.CMOT_FLOAT3, {**shared(falling, ["Night", "Lightning"]), "Rain": inputs["Rain"]})
    if not lib.connect_material_property(bright, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        bad.append("M_DA_Falling.emissive")
    finish(falling, custom(falling, FALL, unreal.CustomMaterialOutputType.CMOT_FLOAT1, inputs), unreal.MaterialProperty.MP_OPACITY)
    unreal.log_warning("SKY made: " + ("everything joined" if not bad else "COULD NOT JOIN " + ", ".join(bad)))


build()
if not unreal.SystemLibrary.get_command_line().count("-run="):
    unreal.SystemLibrary.quit_editor()
