"""Imports the footballer's parts and clips into /Game/Characters/Footballer and makes their material."""
import glob, os, unreal
SRC = os.environ['JF_FBX']; DEST = '/Game/Characters/Footballer'
tools = unreal.AssetToolsHelpers.get_asset_tools(); lib = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')

# Painted cloth and skin: a flat colour, with soft stripes where the second UV channel marks the shirt front and back.
path = '/Game/Materials/M_Footballer'
mat = unreal.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset('M_Footballer', '/Game/Materials', unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(mat)
E = unreal; add = lambda cls, x, y: mel.create_material_expression(mat, cls, x, y); link = mel.connect_material_expressions
def param(cls, name, value, y):
    n = add(cls, -1100, y); n.set_editor_property('parameter_name', name); n.set_editor_property('default_value', value); return n
colour = param(E.MaterialExpressionVectorParameter, 'Colour', unreal.LinearColor(.8, .8, .8, 1), 0)
accent = param(E.MaterialExpressionVectorParameter, 'Accent', unreal.LinearColor(.5, .5, .5, 1), 220)
stripes = param(E.MaterialExpressionScalarParameter, 'Stripes', 0.0, 440); rough = param(E.MaterialExpressionScalarParameter, 'Roughness', 0.75, 540); glow = param(E.MaterialExpressionScalarParameter, 'Glow', 0.0, 640)
uv0 = add(E.MaterialExpressionTextureCoordinate, -1500, 760); uv1 = add(E.MaterialExpressionTextureCoordinate, -1500, 900); uv1.set_editor_property('coordinate_index', 1)
across = add(E.MaterialExpressionComponentMask, -1300, 760); across.set_editor_property('r', True); across.set_editor_property('g', False); link(uv0, '', across, '')
chest = add(E.MaterialExpressionComponentMask, -1300, 900); chest.set_editor_property('r', True); chest.set_editor_property('g', False); link(uv1, '', chest, '')
wave = add(E.MaterialExpressionCosine, -1100, 760); wave.set_editor_property('period', 0.085); centred = add(E.MaterialExpressionAdd, -1200, 700); centred.set_editor_property('const_b', -0.5); link(across, '', centred, 'A'); link(centred, '', wave, '')
sharp = add(E.MaterialExpressionMultiply, -950, 760); sharp.set_editor_property('const_b', 9.0); link(wave, '', sharp, 'A')
edge = add(E.MaterialExpressionSaturate, -820, 760); link(sharp, '', edge, '')
m1 = add(E.MaterialExpressionMultiply, -700, 760); link(edge, '', m1, 'A'); link(chest, '', m1, 'B'); m2 = add(E.MaterialExpressionMultiply, -560, 700); link(m1, '', m2, 'A'); link(stripes, '', m2, 'B')
base = add(E.MaterialExpressionLinearInterpolate, -380, 100); link(colour, '', base, 'A'); link(accent, '', base, 'B'); link(m2, '', base, 'Alpha')
lit = add(E.MaterialExpressionMultiply, -200, 400); link(base, '', lit, 'A'); link(glow, '', lit, 'B')
mel.connect_material_property(base, '', unreal.MaterialProperty.MP_BASE_COLOR); mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS); mel.connect_material_property(lit, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
for use in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS): mel.set_base_material_usage(mat, use)
mel.recompile_material(mat); lib.save_loaded_asset(mat)

def run(file, name, ui):
    t = unreal.AssetImportTask(); t.filename = file; t.destination_path = DEST; t.destination_name = name; t.automated = True; t.replace_existing = True; t.save = True; t.options = ui; tools.import_asset_tasks([t]); return [str(p) for p in t.get_editor_property('imported_object_paths')]
SKELETON = DEST + '/SKM_Footballer_Home_Skeleton'      # named after the body it first came with. Every clip is tied to it, so it stays
skeleton = unreal.load_asset(SKELETON) if lib.does_asset_exist(SKELETON) else None
ONLY = [n for n in os.environ.get('JF_ONLY', '').split(',') if n]      # just these clips, leaving the bodies alone
for file in () if ONLY else sorted(glob.glob(SRC + '/SKM_*.fbx')):
    name = os.path.splitext(os.path.basename(file))[0]
    ui = unreal.FbxImportUI(); ui.automated_import_should_detect_type = False; ui.import_mesh = True; ui.import_as_skeletal = True; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH; ui.import_animations = False; ui.import_materials = False; ui.import_textures = False; ui.create_physics_asset = False
    d = ui.skeletal_mesh_import_data
    for k, v in dict(import_morph_targets=True, use_t0_as_ref_pose=False, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, import_meshes_in_bone_hierarchy=False).items():
        try: d.set_editor_property(k, v)
        except Exception as e: print('JF option', k, 'not settable:', str(e)[:90])
    if skeleton: ui.skeleton = skeleton
    run(file, name, ui); mesh = unreal.load_asset(DEST + '/' + name); skeleton = skeleton or mesh.skeleton
    parts = list(mesh.materials)
    for m in parts: m.set_editor_property('material_interface', mat)
    mesh.set_editor_property('materials', parts); b = mesh.get_bounds()
    print('JF part %-20s z %.0f..%.0f slots %s morphs %s' % (name, b.origin.z - b.box_extent.z, b.origin.z + b.box_extent.z, [str(m.material_slot_name) for m in mesh.materials], [str(m.get_name()) for m in mesh.morph_targets]))
    lib.save_loaded_asset(mesh)
if not lib.does_asset_exist(SKELETON): lib.save_loaded_asset(skeleton)      # saving it again would unsettle every clip
print('JF skeleton', skeleton.get_path_name())
for f in sorted(glob.glob(SRC + '/A_*.fbx')):
    name = os.path.splitext(os.path.basename(f))[0]
    if ONLY and name not in ONLY: continue
    ui = unreal.FbxImportUI(); ui.automated_import_should_detect_type = False; ui.import_mesh = False; ui.import_as_skeletal = True; ui.import_animations = True; ui.import_materials = False; ui.import_textures = False; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION; ui.skeleton = skeleton
    a = ui.anim_sequence_import_data
    for k, v in dict(animation_length=unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME, use_default_sample_rate=False, custom_sample_rate=60, import_bone_tracks=True, remove_redundant_keys=False).items():
        try: a.set_editor_property(k, v)
        except Exception as e: print('JF option', k, 'not settable:', str(e)[:90])
    run(f, name, ui); s = unreal.load_asset('%s/%s' % (DEST, name)); print('JF clip', name, round(s.get_play_length(), 3) if s else 'MISSING')
print('JF_CHARACTERS_DONE')
