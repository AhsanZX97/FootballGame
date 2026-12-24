"""Renders a contact sheet cell. args: scratch, out.png, then cells as 'parts:action:frame:yaw[:zoom[:height[:morphs]]]', with parts such as Body+Shirt_Short."""
import bpy, sys, math
from mathutils import Vector
a = sys.argv[sys.argv.index('--') + 1:]; out, cells = a[0], a[1:]; sc = bpy.context.scene
arm = bpy.data.objects['Armature']; meshes = {o.name.split('_', 1)[1]: o for o in bpy.data.objects if o.type == 'MESH' and o.name.startswith(('SKM_', 'SM_'))}
sc.render.engine = 'BLENDER_EEVEE' if 'BLENDER_EEVEE' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE_NEXT'
try: sc.eevee.taa_render_samples = 6
except Exception: pass
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.55, .68, .85, 1); w.node_tree.nodes['Background'].inputs[1].default_value = .8
sun = bpy.data.objects.new('sun', bpy.data.lights.new('sun', 'SUN')); sun.data.energy = 3.2; sun.rotation_euler = (math.radians(48), 0, math.radians(-35)); sc.collection.objects.link(sun)
bpy.ops.mesh.primitive_plane_add(size=900); g = bpy.context.object; m = bpy.data.materials.new('g'); m.use_nodes = True; m.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (.10, .36, .08, 1); m.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value = .9; g.data.materials.append(m)
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); cam.data.lens = 60; cam.data.clip_end = 5000; sc.collection.objects.link(cam); sc.camera = cam
sc.render.resolution_x = 300; sc.render.resolution_y = 330; sc.render.film_transparent = False; sc.view_settings.view_transform = 'Standard'
import numpy as np, os
tiles = []
for i, c in enumerate(cells):
    f = c.split(':'); mesh, act, fr, yaw = f[0], f[1], float(f[2]), float(f[3]); zoom = float(f[4]) if len(f) > 4 else 1; hz = float(f[5]) if len(f) > 5 else 78
    for k, o in meshes.items(): o.hide_render = k not in mesh.split('+')
    if arm.animation_data is None: arm.animation_data_create()
    if act != '-':
        ac = bpy.data.actions[act]; arm.animation_data.action = ac
        if hasattr(arm.animation_data, 'action_slot') and ac.slots: arm.animation_data.action_slot = ac.slots[0]
    else: arm.animation_data.action = None
    sc.frame_set(int(fr), subframe=fr % 1)
    for o in meshes.values():
        if o.data.shape_keys:
            for kb in o.data.shape_keys.key_blocks: kb.value = 0
            for kb in f[6].split('+') if len(f) > 6 else []:
                if kb in o.data.shape_keys.key_blocks: o.data.shape_keys.key_blocks[kb].value = 1
    y = math.radians(yaw); d = 430 / zoom; t = Vector((0, 0, hz)); cam.location = t + Vector((math.sin(y) * d, -math.cos(y) * d, d * .16)); cam.rotation_euler = (t - cam.location).to_track_quat('-Z', 'Y').to_euler()
    p = out + '.%d.png' % i; sc.render.filepath = p; bpy.ops.render.render(write_still=True); im = bpy.data.images.load(p); px = np.array(im.pixels[:], np.float32).reshape(330, 300, 4); tiles.append(px); os.remove(p)
cols = min(6, len(tiles)); rows = -(-len(tiles) // cols); sheet = np.zeros((rows * 330, cols * 300, 4), np.float32); sheet[..., 3] = 1
for i, t in enumerate(tiles): r = rows - 1 - i // cols; q = i % cols; sheet[r * 330:(r + 1) * 330, q * 300:(q + 1) * 300] = t
im = bpy.data.images.new('s', cols * 300, rows * 330); im.pixels.foreach_set(sheet.ravel()); im.filepath_raw = out; im.file_format = 'PNG'; im.save(); print('SHEET', out)
