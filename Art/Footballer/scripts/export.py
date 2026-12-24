"""Writes one FBX per part of the footballer and one per clip."""
import bpy, sys, os
out = sys.argv[-1] + '/out'; os.makedirs(out, exist_ok=True); sc = bpy.context.scene; arm = bpy.data.objects['Armature']
common = dict(use_selection=True, global_scale=1.0, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', axis_forward='-Z', axis_up='Y', add_leaf_bones=False, use_armature_deform_only=False, use_mesh_modifiers=False, mesh_smooth_type='FACE', path_mode='STRIP')
def pick(*o):
    bpy.ops.object.select_all(action='DESELECT')
    for x in o: x.hide_viewport = False; x.select_set(True)
    bpy.context.view_layer.objects.active = arm
arm.animation_data_create(); arm.animation_data.action = None
for pb in arm.pose.bones: pb.matrix_basis.identity()
bpy.context.view_layer.update()
for o in [o for o in bpy.data.objects if o.type == 'MESH' and o.name.startswith('SKM')]:
    pick(arm, o); bpy.ops.export_scene.fbx(filepath='%s/%s.fbx' % (out, o.name), object_types={'ARMATURE', 'MESH'}, bake_anim=False, **common)
n = 0
for a in list(bpy.data.actions):
    if not a.layers: continue
    arm.animation_data.action = a; arm.animation_data.action_slot = a.slots[0]; sc.frame_start = 0; sc.frame_end = int(round(a.frame_range[1])); pick(arm)
    bpy.ops.export_scene.fbx(filepath='%s/A_%s.fbx' % (out, a.name), object_types={'ARMATURE'}, bake_anim=True, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, **common); n += 1
print('EXPORT clips', n)
