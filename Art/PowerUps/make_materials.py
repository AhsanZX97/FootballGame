"""Makes the materials the power-up effects are drawn with, in /Game/Materials."""
import unreal

tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
E = unreal


def start(name):
    path = '/Game/Materials/' + name
    mat = unreal.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name, '/Game/Materials', unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    return mat


class Graph:
    def __init__(self, mat):
        self.mat = mat
        self.row = 0

    def add(self, cls, **properties):
        self.row += 1
        node = mel.create_material_expression(self.mat, cls, -1600 + 160 * (self.row % 9), 140 * (self.row // 9))
        for key, value in properties.items():
            node.set_editor_property(key, value)
        return node

    def binary(self, cls, a, b):
        node = self.add(cls)
        for pin, source in (('A', a), ('B', b)):
            if isinstance(source, (int, float)):
                node.set_editor_property('const_' + pin.lower(), float(source))
            else:
                assert mel.connect_material_expressions(source, '', node, pin), (cls, pin)
        return node

    def mul(self, a, b): return self.binary(E.MaterialExpressionMultiply, a, b)
    def plus(self, a, b): return self.binary(E.MaterialExpressionAdd, a, b)
    def minus(self, a, b): return self.binary(E.MaterialExpressionSubtract, a, b)
    def over(self, a, b): return self.binary(E.MaterialExpressionDivide, a, b)

    def unary(self, cls, a):
        node = self.add(cls)
        assert mel.connect_material_expressions(a, '', node, ''), cls
        return node

    def scalar(self, name, value): return self.add(E.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)
    def vector(self, name, value): return self.add(E.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value))

    def facing(self):
        """1 where the surface faces the camera, 0 at the silhouette."""
        return self.unary(E.MaterialExpressionOneMinus, self.add(E.MaterialExpressionFresnel, exponent=1.0, base_reflect_fraction=0.0))

    def finish(self, emissive, opacity, *usages, mask=False):
        assert mel.connect_material_property(emissive, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        assert mel.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY_MASK if mask else unreal.MaterialProperty.MP_OPACITY)
        for usage in usages:
            mel.set_base_material_usage(self.mat, usage)
        mel.recompile_material(self.mat)
        lib.save_loaded_asset(self.mat)
        print('JF made', self.mat.get_path_name())


# A soft blob. Each instance brings its own colour (custom data 0-2) and opacity (3).
g = Graph(start('M_Spark'))
colour = g.add(E.MaterialExpressionPerInstanceCustomData3Vector, data_index=0, const_default_value=unreal.LinearColor(1, 1, 1, 1))
alpha = g.add(E.MaterialExpressionPerInstanceCustomData, data_index=3, const_default_value=1.0)
facing = g.facing()
g.finish(colour, g.unary(E.MaterialExpressionSaturate, g.mul(g.mul(facing, facing), g.mul(alpha, 1.6))), unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)

# A glowing skin. Fill is how solid the middle is and Rim how much is added at the silhouette.
# With Fade at 1 it thins out with height, over FadeHeight cm around the object's middle.
g = Graph(start('M_Aura'))
colour = g.mul(g.vector('Colour', (1, 1, 1, 1)), g.scalar('Glow', 1.0))
edge = g.unary(E.MaterialExpressionOneMinus, g.facing())
body = g.plus(g.scalar('Fill', 0.1), g.mul(g.scalar('Rim', 0.9), g.mul(edge, edge)))


def height(node):
    mask = g.add(E.MaterialExpressionComponentMask, r=False, g=False, b=True, a=False)
    assert mel.connect_material_expressions(node, '', mask, '')
    return mask


up = g.minus(height(g.add(E.MaterialExpressionWorldPosition)), height(g.add(E.MaterialExpressionObjectPositionWS)))
left = g.unary(E.MaterialExpressionOneMinus, g.unary(E.MaterialExpressionSaturate, g.plus(g.over(up, g.scalar('FadeHeight', 100.0)), 0.5)))
fade = g.add(E.MaterialExpressionLinearInterpolate, const_a=1.0)
mel.connect_material_expressions(g.mul(left, left), '', fade, 'B')
mel.connect_material_expressions(g.scalar('Fade', 0.0), '', fade, 'Alpha')
opacity = g.mul(g.mul(g.unary(E.MaterialExpressionSaturate, body), fade), g.scalar('Opacity', 1.0))
g.finish(colour, g.unary(E.MaterialExpressionSaturate, opacity), unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS)

# A flat outline round a solid shape: a slightly bigger copy of it that only shows its far side.
g = Graph(start('M_Outline'))
g.mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
g.mat.set_editor_property('two_sided', True)
far = g.mul(g.add(E.MaterialExpressionTwoSidedSign), -1.0)
g.finish(g.vector('Colour', (0, 0, 0, 1)), far, mask=True)

# A crisp line round the edge of a see-through ball. Width is a share of its radius.
g = Graph(start('M_Rim'))
width = g.scalar('Width', 0.08)
reach = g.unary(E.MaterialExpressionSquareRoot, g.mul(width, g.minus(2.0, width)))
line = g.unary(E.MaterialExpressionSaturate, g.mul(g.minus(reach, g.facing()), 14.0))
g.finish(g.vector('Colour', (0, 0, 0, 1)), line)
print('JF_MATERIALS_DONE')
