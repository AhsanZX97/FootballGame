"""Imports everything the footballer can wear into /Game/Locker, with the materials it is drawn with in /Game/Materials."""
import glob
import os

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SCULPTS = os.environ['JF_FBX']
ONLY = os.environ.get('JF_ONLY', '')      # 'materials' leaves the meshes alone, and anything else is part of the names of the ones to bring in, with commas between
E = unreal
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')


def bring_in(file, folder, name, options=None):
    task = unreal.AssetImportTask()
    for key, value in dict(filename=file, destination_path=folder, destination_name=name, automated=True, replace_existing=True, save=False, options=options).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    return unreal.load_asset(folder + '/' + name)


# ---- textures ------------------------------------------------------------------------------------------------------------
textures = {}
for name in ('T_Face', 'T_Digits'):
    texture = bring_in(os.path.join(HERE, name + '.png'), '/Game/Locker', name)
    texture.set_editor_property('srgb', False)
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_BC7)
    texture.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('never_stream', True)
    lib.save_loaded_asset(texture)
    textures[name] = texture
    print('JF texture', name, texture.blueprint_get_size_x(), texture.blueprint_get_size_y())


# ---- materials -----------------------------------------------------------------------------------------------------------
class Material:
    def __init__(self, name, **properties):
        path = '/Game/Materials/' + name
        self.asset = unreal.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name, '/Game/Materials', unreal.Material, unreal.MaterialFactoryNew())
        mel.delete_all_material_expressions(self.asset)
        for key, value in properties.items():
            self.asset.set_editor_property(key, value)
        self.row = 0

    def add(self, cls, **properties):
        self.row += 1
        node = mel.create_material_expression(self.asset, cls, -1400 + 300 * (self.row % 4), 130 * (self.row // 4))
        for key, value in properties.items():
            node.set_editor_property(key, value)
        return node

    def scalar(self, name, value): return self.add(E.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)
    def uv(self, channel): return self.add(E.MaterialExpressionTextureCoordinate, coordinate_index=channel)
    def texture(self, name, asset): return self.add(E.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=asset, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)

    def vector(self, name, value):
        """All four channels of it."""
        node = self.add(E.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value))
        joined = self.add(E.MaterialExpressionAppendVector)
        assert mel.connect_material_expressions(node, '', joined, 'A') and mel.connect_material_expressions(node, 'A', joined, 'B')
        return joined

    def code(self, text, output, **inputs):
        node = self.add(E.MaterialExpressionCustom, code=text.strip(), output_type=output)
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        node.set_editor_property('inputs', pins)
        for name, source in inputs.items():
            assert mel.connect_material_expressions(source, '', node, name), name
        return node

    def part(self, source, **channels):
        node = self.add(E.MaterialExpressionComponentMask, **{'r': False, 'g': False, 'b': False, 'a': False, **channels})
        assert mel.connect_material_expressions(source, '', node, '')
        return node

    def times(self, a, b):
        node = self.add(E.MaterialExpressionMultiply)
        assert mel.connect_material_expressions(a, '', node, 'A') and mel.connect_material_expressions(b, '', node, 'B')
        return node

    def out(self, **sources):
        for name, source in sources.items():
            assert mel.connect_material_property(source, '', getattr(unreal.MaterialProperty, 'MP_' + name.upper())), name

    def finish(self, *usages):
        for usage in usages:
            mel.set_base_material_usage(self.asset, usage)
        mel.recompile_material(self.asset)
        lib.save_loaded_asset(self.asset)
        print('JF material', self.asset.get_name())


FLOAT1, FLOAT3, FLOAT4 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT4
SKELETAL, MORPHS = unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS

# The sculpting scripts leave each point's place in the UVs, in cm: X across to the footballer's left, Y backwards, Z up. Importing turns V upside down.
PLACE = 'float X = (UV0.x - 0.5) * 100, Z = (1 - UV0.y) * 150, Y = (0.5 - UV1.y) * 100;\n'

# One cell of T_Face, placed on the front of the head. Place is how far from the middle, how high, how tilted and how far across. Size is width, height and cell, and a width below zero turns it back to front.
FEATURE = '''
struct FFace
{
    float3 Cell(Texture2D Sheet, SamplerState SheetSampler, float2 Q, float Index)
    {
        float Inside = all(abs(Q) < 0.495) ? 1.0 : 0.0;
        float2 Corner = float2(fmod(Index, 8.0), floor(Index / 8.0));
        return Texture2DSample(Sheet, SheetSampler, (Corner + clamp(float2(Q.x + 0.5, 0.5 - Q.y), 0.005, 0.995)) / 8.0).rgb * Inside;
    }
    float3 Feature(Texture2D Sheet, SamplerState SheetSampler, float2 P, float4 Place, float4 Size, bool bPair)
    {
        float2 Q = P - float2(Place.w, Place.y);
        Q.x = (bPair ? abs(Q.x) : Q.x) - Place.x;
        float S, C;
        sincos(Place.z, S, C);
        return Cell(Sheet, SheetSampler, float2(Q.x * C + Q.y * S, Q.y * C - Q.x * S) / (max(abs(Size.xy), 0.01) * (step(0.0, Size.xy) * 2.0 - 1.0)), Size.z);
    }
    float3 Lay(float3 Under, float3 Ink, float3 First, float3 Second)
    {
        return Under * (1 - saturate(Ink.r + Ink.g + Ink.b)) + First * Ink.r + Second * Ink.g + 0.95 * Ink.b;
    }
} Face;
'''

m = Material('M_Face')
paint = m.code(FEATURE + PLACE + '''
float2 P = float2(X, Z);
float Front = smoothstep(-4.0, -8.0, Y);
float3 Cheek = Face.Feature(Sheet, SheetSampler, P, CheekPlace, CheekSize, true) * Front * CheekSize.w;
float3 Mouth = Face.Feature(Sheet, SheetSampler, P, MouthPlace, MouthSize, false) * Front;
float3 Eye = Face.Feature(Sheet, SheetSampler, P, EyePlace, EyeSize, true) * Front;
float3 Brow = Face.Feature(Sheet, SheetSampler, P, BrowPlace, BrowSize, true) * Front;
float3 Colour = Face.Lay(Skin.rgb, Cheek, CheekColour.rgb, CheekColour.rgb);
Colour = Face.Lay(Colour, Mouth, MouthInk.rgb, MouthInside.rgb);
Colour = Face.Lay(Colour, Eye, EyeInk.rgb, EyeIris.rgb);
Colour = Face.Lay(Colour, Brow, BrowInk.rgb, BrowInk.rgb);
return float4(Colour, saturate(Eye.r + Eye.g + Eye.b));
''', FLOAT4, UV0=m.uv(0), UV1=m.uv(1), Sheet=m.texture('Sheet', textures['T_Face']), Skin=m.vector('Colour', (.8, .5, .35, 1)),
    EyePlace=m.vector('EyePlace', (9.2, 119.6, 0, 0)), EyeSize=m.vector('EyeSize', (13, 13, 0, 1)), EyeInk=m.vector('EyeInk', (.01, .01, .015, 1)), EyeIris=m.vector('EyeIris', (.1, .3, .7, 1)),
    BrowPlace=m.vector('BrowPlace', (9.4, 129.4, 0, 0)), BrowSize=m.vector('BrowSize', (14, 14, 24, 1)), BrowInk=m.vector('BrowInk', (.1, .045, .02, 1)),
    MouthPlace=m.vector('MouthPlace', (0, 108.8, 0, 0)), MouthSize=m.vector('MouthSize', (18, 18, 32, 1)), MouthInk=m.vector('MouthInk', (.12, .02, .02, 1)), MouthInside=m.vector('MouthInside', (.8, .15, .15, 1)),
    CheekPlace=m.vector('CheekPlace', (12, 112, 0, 0)), CheekSize=m.vector('CheekSize', (24, 24, 48, 0)), CheekColour=m.vector('CheekColour', (.9, .2, .2, 1)))
colour = m.part(paint, r=True, g=True, b=True)
m.out(base_color=colour, emissive_color=m.times(colour, m.scalar('Glow', .2)), roughness=m.code('return lerp(Rough, 0.35, Eyes);', FLOAT1, Rough=m.scalar('Roughness', .6), Eyes=m.part(paint, a=True)))
m.finish(SKELETAL, MORPHS)

m = Material('M_Kit')
colour = m.code('''
struct FKit
{
    float In(float Distance) { return saturate(0.5 - Distance * 4.0); }
    float Digit(Texture2D Sheet, SamplerState SheetSampler, float Which, float2 Q)
    {
        float Inside = all(abs(Q - 0.5) < 0.495) ? 1.0 : 0.0;
        return Texture2DSample(Sheet, SheetSampler, float2(fmod(Which, 8.0) + saturate(Q.x), (floor(Which / 8.0) + 1.0 - saturate(Q.y)) * 4.0) / 8.0).r * Inside;
    }
    float Number(Texture2D Sheet, SamplerState SheetSampler, float Value, float2 P, float Tall)
    {
        float2 Q = P / float2(Tall * 0.52, Tall) + float2(0, 0.5);
        float Tens = floor(Value / 10.0), Ones = fmod(Value, 10.0);
        float Two = Digit(Sheet, SheetSampler, Tens, Q + float2(1, 0)) + Digit(Sheet, SheetSampler, Ones, Q);
        return Tens < 0.5 ? Digit(Sheet, SheetSampler, Ones, Q + float2(0.5, 0)) : Two;
    }
} Kit;
''' + PLACE + '''
float Body = Kit.In(abs(X) - 17.0), Mark = 0;      // not the sleeves, which are held straight out where X is measured
int Which = (int)(Pattern + 0.5);
if (Which == 1) Mark = saturate(cos(X * 6.28318 / 8.5) * 9.0) * Body;
else if (Which == 2) Mark = Kit.In(abs(frac(X / 4.4 + 0.5) - 0.5) * 4.4 - 0.45) * Body;
else if (Which == 3) Mark = saturate(cos((Z - 60.0) * 6.28318 / 10.5) * 9.0);
else if (Which == 4) Mark = Kit.In(-X);
else if (Which == 5) Mark = lerp(Kit.In(-X), Kit.In(X), Kit.In(78.0 - Z));
else if (Which == 6) Mark = Kit.In(abs(X * 0.74 + (Z - 79.0) * 0.67) - 4.6) * Body;
else if (Which == 7) Mark = Kit.In(abs(X) - 5.6) * Body;
else if (Which == 8) Mark = Kit.In(abs(Z - 80.0) - 5.6) * Body;
else if (Which == 9) Mark = abs(Kit.In(abs(frac(X / 13.0 + 0.25) - 0.5) * 13.0 - 3.25) - Kit.In(abs(frac(Z / 13.0) - 0.5) * 13.0 - 3.25));
else if (Which == 10) Mark = Kit.In(16.0 - abs(X));
else if (Which == 11) Mark = 1.0 - smoothstep(60.0, 90.0, Z);
else if (Which == 12) Mark = max(Kit.In(abs(Z - 79.0 - abs(X) * 0.62) - 2.4), Kit.In(abs(Z - 70.0 - abs(X) * 0.62) - 2.4)) * Body;
else if (Which == 20) Mark = Kit.In(abs(Y) - 2.3) * Kit.In(7.0 - abs(X));
else if (Which == 21) Mark = Kit.In(Z - Hem);
float3 Colour = lerp(First.rgb, Second.rgb, Mark);
float Shown = 0;
if (Numbers.y > 0.5) Shown = Kit.Number(Sheet, SheetSampler, Numbers.x, float2(-X, Z - 79.0), 17.0) * step(0, Y);
if (Numbers.z > 0.5) Shown += Kit.Number(Sheet, SheetSampler, Numbers.x, float2(X, Z - 80.0), 11.5) * step(Y, 0);
return lerp(Colour, NumberColour.rgb, saturate(Shown) * Body);
''', FLOAT3, UV0=m.uv(0), UV1=m.uv(1), Sheet=m.texture('Sheet', textures['T_Digits']), Pattern=m.scalar('Pattern', 0), Hem=m.scalar('Hem', 45), First=m.vector('Colour', (.02, .3, .95, 1)), Second=m.vector('Second', (.01, .18, .6, 1)),
    Numbers=m.vector('Numbers', (10, 0, 0, 0)), NumberColour=m.vector('NumberColour', (.95, .95, .97, 1)))
m.out(base_color=colour, emissive_color=m.times(colour, m.scalar('Glow', .2)), roughness=m.scalar('Roughness', .8))
m.finish(SKELETAL)


def item(name, masked):
    """One colour, or two that fade into each other up the item. Hair can also be cut off along the slope that hats sit on, as set by rim() in wardrobe.py."""
    m = Material(name, blend_mode=unreal.BlendMode.BLEND_MASKED if masked else unreal.BlendMode.BLEND_OPAQUE, two_sided=masked)
    colour = m.code('return lerp(Tips.rgb, First.rgb, lerp(1.0, smoothstep(Fade.y - Fade.z - 0.001, Fade.y + Fade.z + 0.001, 1.0 - UV0.y), Fade.x));', FLOAT3,
        UV0=m.uv(0), First=m.vector('Colour', (.8, .1, .1, 1)), Tips=m.vector('Tips', (.8, .8, .1, 1)), Fade=m.vector('Fade', (0, .5, .2, 0)))
    m.out(base_color=colour, emissive_color=m.times(colour, m.scalar('Glow', .2)), roughness=m.scalar('Roughness', .7), metallic=m.scalar('Metallic', 0))
    if masked:
        m.out(opacity_mask=m.code('float Y = (UV1.x - 0.5) * 100, Z = (1 - UV1.y) * 150;\nreturn (Y + 20.0) * 0.231 + (Z - 134.0 - Cut.y) * 0.973 > 0.6 ? 1.0 - Cut.x : 1.0;', FLOAT1, UV1=m.uv(1), Cut=m.vector('Cut', (0, 0, 0, 0))))
    m.finish()


item('M_Item', False)
item('M_Hair', True)

# The same drawings on a card in the locker.
m = Material('M_FaceIcon', material_domain=unreal.MaterialDomain.MD_UI, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
paint = m.code(FEATURE + '''
float2 Q = float2(UV0.x - 0.5, 0.5 - UV0.y) * View.xy;
Q.x = View.z > 0.5 ? abs(Q.x) - View.w : Q.x;
float3 Ink = Face.Cell(Sheet, SheetSampler, Q, Index);
float Shown = saturate(Ink.r + Ink.g + Ink.b);
return float4(Face.Lay(0, Ink, First.rgb, Second.rgb) / max(Shown, 0.001), Shown);
''', FLOAT4, UV0=m.uv(0), Sheet=m.texture('Sheet', textures['T_Face']), Index=m.scalar('Index', 0), View=m.vector('View', (1, 1, 0, 0)), First=m.vector('First', (.01, .01, .015, 1)), Second=m.vector('Second', (.1, .3, .7, 1)))
m.out(emissive_color=m.part(paint, r=True, g=True, b=True), opacity=m.part(paint, a=True))
m.finish()


# ---- meshes --------------------------------------------------------------------------------------------------------------
if ONLY != 'materials':
    plain = unreal.load_asset('/Game/Materials/M_Item')
    options = unreal.FbxImportUI()
    for key, value in dict(automated_import_should_detect_type=False, import_mesh=True, import_as_skeletal=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH, import_materials=False, import_textures=False, import_animations=False).items():
        options.set_editor_property(key, value)
    for key, value in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, build_nanite=False, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items():
        options.static_mesh_import_data.set_editor_property(key, value)
    for file in sorted(glob.glob(SCULPTS + '/SM_*.fbx')):
        name = os.path.splitext(os.path.basename(file))[0]
        if ONLY and not any(part in name for part in ONLY.split(',')):
            continue
        mesh = bring_in(file, '/Game/Locker', name, options)
        slots = list(mesh.static_materials)
        for slot in slots:
            slot.set_editor_property('material_interface', plain)
        mesh.set_editor_property('static_materials', slots)
        lib.save_loaded_asset(mesh)
        box = mesh.get_bounding_box()
        print('JF mesh %-22s %-18s z %.0f..%.0f y %.0f..%.0f' % (name, ','.join(str(s.material_slot_name) for s in slots), box.min.z, box.max.z, box.min.y, box.max.y))
print('JF_LOCKER_DONE')
