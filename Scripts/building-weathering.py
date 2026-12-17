"""Apply the ground-level weathering pass to the existing architectural materials."""
import unreal as u

lib = u.MaterialEditingLibrary
assets = u.EditorAssetLibrary
tag = 'JD architectural weathering'

# A continuous, world-space mask avoids synchronized stains on tiled facades.
# The underlying scanned colour provides grain and dark grout detail.
noise = '''
float JDWeatherNoise(float2 p)
{
    float2 cell = floor(p);
    float2 blend = frac(p);
    blend *= blend * (3.0 - 2.0 * blend);
    float4 corners = frac(.1031 * (cell.x + float4(0, 1, 0, 1))
                       + .1277 * (cell.y + float4(0, 0, 1, 1)));
    corners *= corners + 19.19;
    corners = frac(corners * (corners + 1.71));
    return lerp(lerp(corners.x, corners.y, blend.x), lerp(corners.z, corners.w, blend.x), blend.y);
}
'''

walls = '''
float3 world = Position * .01;
float3 normal = abs(normalize(cross(ddx(world), ddy(world)) + float3(0, 0, 1e-10)));
float wall = 1.0 - smoothstep(.15, .63, normal.z);
// Both mountain branches share the same ground profile, including the plateau.
float ground = clamp((-world.y - 1400.0) * .08, 0.0, 100.0);
float z = max(0.0, world.z - ground);
if (wall < .001 || z >= 12.0)
    return float4(Coating, Finish);

float along = normal.y > normal.x ? world.x + .31 * world.y : world.y + .37 * world.x;
float2 plane = float2(along, z);
float patches = JDWeatherNoise(plane * float2(.68, 1.46));
float runoff = JDWeatherNoise(plane * float2(5.9, .27) + float2(37.1, 16.6));
float damp = (1.0 - smoothstep(.015, .34 + 1.02 * patches, z)) * (.48 + .52 * patches);
float streaks = smoothstep(.56, .90, runoff) * (.30 + .70 * patches);
// Weathering gathers under the shop fascia, then feathers into the wall below.
float ledge = smoothstep(2.55, 4.72, z) * (1.0 - smoothstep(4.76, 5.08, z));
float rain = streaks * (.35 * (1.0 - smoothstep(4.3, 11.9, z)) + .48 * ledge);
float shadow = saturate(wall * STRENGTH * (.73 * damp + rain));
float dust = wall * STRENGTH * (1.0 - smoothstep(.02, .53 + .75 * patches, z))
    * (.34 + .66 * patches) * (.13 + .28 * runoff);
float3 wetColour = Coating * float3(.42, .36, .28);
float3 dustyColour = Coating * float3(1.18, 1.11, 1.02) + float3(.066, .045, .022);
float3 weathered = lerp(lerp(Coating, wetColour, shadow), dustyColour, dust);
return float4(weathered, lerp(Finish, .90, saturate(1.8 * dust + .45 * shadow)));
'''

paving = '''
float2 world = Position.xy * .01;
float patches = smoothstep(.20, .82, JDWeatherNoise(world * .39));
float sediment = smoothstep(.40, .83, JDWeatherNoise(world * float2(.91, 1.37) + 83.0));
float grout = saturate((.124 - dot(Coating, float3(.2126, .7152, .0722))) * 8.0);
float wear = (.20 + .80 * patches) * (.44 + .56 * sediment);
float3 damp = Coating * float3(.65, .59, .52);
float3 powder = Coating * float3(1.12, 1.05, .95) + float3(.025, .018, .010);
float3 weathered = lerp(lerp(Coating, damp, wear * (.40 + .37 * grout)), powder, .21 * patches * grout);
return float4(weathered, lerp(Finish, .88, .29 * wear));
'''


def node(material, name, x, y, **properties):
    expression = lib.create_material_expression(material, getattr(u, 'MaterialExpression' + name), x, y)
    for key, value in properties.items():
        expression.set_editor_property(key, value)
    return expression


def input_node(material, prop):
    expression = lib.get_material_property_input_node(material, prop)
    assert expression, (material.get_name(), prop)
    return expression, lib.get_material_property_input_node_output_name(material, prop)


def weather(material, code):
    for expression in lib.get_material_expressions(material):
        if isinstance(expression, u.MaterialExpressionCustom) and expression.get_editor_property('description') == tag:
            expression.set_editor_property('preamble', noise)
            expression.set_editor_property('code', code)
            return

    colour = u.MaterialProperty.MP_BASE_COLOR
    roughness = u.MaterialProperty.MP_ROUGHNESS
    original = {
        'Coating': input_node(material, colour),
        'Finish': input_node(material, roughness),
        'Position': (node(material, 'WorldPosition', -690, -570), ''),
    }
    pins = []
    for name in original:
        pin = u.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    layer = node(material, 'Custom', -410, -475, description=tag, preamble=noise,
                 inputs=pins, code=code, output_type=u.CustomMaterialOutputType.CMOT_FLOAT4)
    for name, (source, channel) in original.items():
        assert lib.connect_material_expressions(source, channel, layer, name), (material.get_name(), name)

    for i, prop in enumerate((colour, roughness)):
        rgb = prop == colour
        output = node(material, 'ComponentMask', -138, -475 + i * 118, r=rgb, g=rgb, b=rgb, a=not rgb)
        assert lib.connect_material_expressions(layer, '', output, '')
        assert lib.connect_material_property(output, '', prop)


for suffix, strength in (('CStone', .74), ('CTile', .72), ('CBrick', 1.04), ('CStore', .48),
                         ('798Brick', 1.04), ('798Metal', .68), ('WallArt', .91),
                         ('CafeBrick', .86), ('CWalk', 0.0)):
    name = 'M_JD' + suffix
    material = assets.load_asset('/Game/Art/' + name)
    assert material, name
    weather(material, paving if suffix == 'CWalk' else walls.replace('STRENGTH', str(strength)))
    assert assets.save_loaded_asset(material, False), name
    u.log('JD building weathering saved ' + name)
u.log('JD BUILDING WEATHERING READY')
