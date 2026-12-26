"""Brings what scenery.py modelled into /Game/Venues, and makes the materials it is drawn with in /Game/Materials."""
import glob
import os

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ONLY = os.environ.get('JF_ONLY', '')      # 'materials' leaves the meshes alone, and anything else is part of the names of the ones to bring in, with commas between
E = unreal
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
FLOAT1, FLOAT3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3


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
    def vector(self, name, value): return self.add(E.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value, 1))

    def code(self, text, output, **inputs):
        """Each input is a node, or a node and which of its outputs."""
        node = self.add(E.MaterialExpressionCustom, code=text.strip(), output_type=output)
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        node.set_editor_property('inputs', pins)
        for name, source in inputs.items():
            source, pin = source if isinstance(source, tuple) else (source, '')
            assert mel.connect_material_expressions(source, pin, node, name), name
        return node

    def finish(self, *usages, **outputs):
        for name, source in outputs.items():
            assert mel.connect_material_property(source, '', getattr(unreal.MaterialProperty, 'MP_' + name.upper())), name
        for usage in usages:
            mel.set_base_material_usage(self.asset, usage)
        mel.recompile_material(self.asset)
        lib.save_loaded_asset(self.asset)
        print('JF material', self.asset.get_name())


INSTANCES = unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES

# The colours painted on the points, and a tint for each instance. Alpha is how much a point does not glow.
m = Material('M_Scenery')
paint = m.add(E.MaterialExpressionVertexColor)
colour = m.code('return pow(saturate(Paint), 2.2) * Tint;', FLOAT3, Paint=paint, Tint=m.add(E.MaterialExpressionPerInstanceCustomData3Vector, data_index=0, const_default_value=unreal.LinearColor(1, 1, 1, 1)))
light = m.code('return Colour * ((1.0 - Dull) * 8.0 * Lamps + Glow);', FLOAT3, Colour=colour, Dull=(paint, 'A'), Lamps=m.scalar('Lamps', 1), Glow=m.scalar('Glow', 0))
m.finish(INSTANCES, base_color=colour, emissive_color=light, roughness=m.scalar('Roughness', .85))

# Netting, or a wall of light, for the walls of the cage. It has one side, so from behind it is not there at all, and the camera can look in through it.
# The lines are drawn by place rather than by UV. Every wall runs along X or Y, so adding the two gives how far along it is.
m = Material('M_Fence', blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, float_precision_mode=unreal.MaterialFloatPrecisionMode.MFPM_FULL)
opacity = m.code('''
float2 P = float2(World.x + World.y, World.z);
P = Slant > 0.5 ? float2(P.x + P.y, P.x - P.y) * 0.7071 : P;
float2 Away = (0.5 - abs(frac(P / Spacing) - 0.5)) * Spacing;
float2 Soft = max(fwidth(P), 0.01);
float2 Line = saturate((Width * 0.5 - Away) / Soft + 0.5) * saturate(Width / Soft);
return saturate(Fill + max(Line.x, Line.y) * Opacity);
''', FLOAT1, World=m.add(E.MaterialExpressionWorldPosition), Slant=m.scalar('Slant', 1), Spacing=m.scalar('Spacing', 24), Width=m.scalar('Width', 1.6), Fill=m.scalar('Fill', 0), Opacity=m.scalar('Opacity', .6))
m.finish(INSTANCES, emissive_color=m.vector('Colour', (.8, .85, .9)), opacity=opacity)

# The sky, on the inside of a huge ball. SunWay points at the sun, and SunSize is how wide it is in degrees.
m = Material('M_Sky', shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, is_sky=True, float_precision_mode=unreal.MaterialFloatPrecisionMode.MFPM_FULL)
sky = m.code('''
float3 D = -normalize(Eye);
float3 Colour = lerp(Horizon, Zenith, pow(saturate(D.z), 0.55));
Colour = lerp(Colour, Below, smoothstep(0.0, -0.10, D.z));
float Facing = dot(D, normalize(SunWay));
float Edge = cos(radians(SunSize * 0.5));
Colour += Sun * (smoothstep(Edge - 0.0006, Edge + 0.0006, Facing) + 0.35 * pow(saturate(Facing), 48.0) + 0.12 * pow(saturate(Facing), 8.0));
float3 Cell = D * 90.0;
float Dice = frac(sin(dot(floor(Cell), float3(12.9898, 78.233, 37.719))) * 43758.5453);
Colour += Stars * step(0.988, Dice) * saturate(1.0 - 3.2 * length(frac(Cell) - 0.5)) * saturate(D.z * 5.0);
return Colour;
''', FLOAT3, Eye=m.add(E.MaterialExpressionCameraVectorWS), Horizon=m.vector('Horizon', (.6, .8, 1)), Zenith=m.vector('Zenith', (.1, .35, .9)), Below=m.vector('Below', (.3, .4, .3)),
    SunWay=m.vector('SunWay', (1, 0, .5)), Sun=m.vector('Sun', (1, .9, .7)), SunSize=m.scalar('SunSize', 4), Stars=m.scalar('Stars', 0))
m.finish(emissive_color=sky)


if ONLY != 'materials':
    material = unreal.load_asset('/Game/Materials/M_Scenery')
    options = unreal.FbxImportUI()
    for key, value in dict(automated_import_should_detect_type=False, import_mesh=True, import_as_skeletal=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH, import_materials=False, import_textures=False, import_animations=False).items():
        options.set_editor_property(key, value)
    for key, value in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, build_nanite=False, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                           vertex_color_import_option=unreal.VertexColorImportOption.REPLACE).items():
        options.static_mesh_import_data.set_editor_property(key, value)
    for file in sorted(glob.glob(HERE + '/out/SM_*.fbx')):
        name = os.path.splitext(os.path.basename(file))[0]
        if ONLY and not any(part in name for part in ONLY.split(',')):
            continue
        task = unreal.AssetImportTask()
        for key, value in dict(filename=file, destination_path='/Game/Venues', destination_name=name, automated=True, replace_existing=True, save=False, options=options).items():
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
        mesh = unreal.load_asset('/Game/Venues/' + name)
        slots = list(mesh.static_materials)
        for slot in slots:
            slot.set_editor_property('material_interface', material)
        mesh.set_editor_property('static_materials', slots)
        lib.save_loaded_asset(mesh)
        box = mesh.get_bounding_box()
        print('JF mesh %-18s %d slots, z %.0f..%.0f' % (name, len(slots), box.min.z, box.max.z))
print('JF_VENUES_DONE')
