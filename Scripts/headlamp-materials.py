"""Generate original low-beam photometry and fluted lens masks in UE Python."""
from pathlib import Path
import math
import struct
import zlib


def smooth(t):
    t = min(1., max(0., t))
    return t*t*(3.-2.*t)


def dipped(u, v):
    # UE spot light functions use local (up, right) / (forward*tan(outer)).
    # A rising cutoff on the passenger side illuminates the near-side verge.
    half = .57735026919  # 30 degrees
    down, side = (1.-2.*u)*half, (2.*v-1.)*half
    cutoff = .0175 - .008*smooth((side+.015)/.12)
    shutter = smooth((down-cutoff+.006)/.012)
    if not shutter or down > .49:
        return (0.,)
    core = math.exp(-((side-.022)/.202)**2) / (1.+(down/.044)**3.65)
    wash = math.exp(-((side-.038)/.42)**2) / (1.+(down/.070)**4.05)
    # Protect the dim foreground from quantisation. The shader squares this channel.
    return (math.sqrt(shutter*(.84*core+.16*wash)*smooth((.49-down)/.14)),)


def lens(u, v):
    # Linear channels for M_JDE46Finish: albedo scale, roughness, radiance.
    x, z = 2.*u-1., 1.-2.*v
    r = math.hypot(x, z)
    flute = math.cos(84.*x+1.9*z*z)*math.cos(13.*z)
    ring = math.exp(-((r-.782)/.043)**2)
    curb = smooth((1.-r)/.21)
    peak = math.exp(-((x/.47)**2+((z+.09)/.245)**2))
    return (.27+curb*(.21+.10*flute+.24*ring+.19*peak),
            .51+.16*flute, curb*(.068+.12*ring+peak*(.77+.10*flute)))


def png(width, height, fn):
    def chunk(name, payload):
        return (struct.pack('>I', len(payload))+name+payload+
                struct.pack('>I', zlib.crc32(name+payload)))
    hdr = struct.pack('>IIBBBBB', width, height, 8, 0 if fn is dipped else 2, 0, 0, 0)
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        for x in range(width):
            for channel in fn((x+.5)/width, (y+.5)/height):
                raw.append(round(255.*channel))
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR', hdr)+
            chunk(b'IDAT', zlib.compress(raw, 6))+chunk(b'IEND', b''))


def build():
    import unreal as u
    folder = '/Game/Art'
    root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data'/'CarArt'
    root.mkdir(parents=True, exist_ok=True)
    assets = u.EditorAssetLibrary
    tools = u.AssetToolsHelpers.get_asset_tools()
    lib = u.MaterialEditingLibrary

    def texture(name, fn, compression):
        path = root/(name+'.png')
        path.write_bytes(png(1024 if fn is dipped else 512, 512, fn))
        task = u.AssetImportTask()
        for key, value in dict(filename=str(path), destination_path=folder, automated=True,
                               replace_existing=True, save=True).items():
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
        tex = assets.load_asset(folder+'/'+name)
        assert isinstance(tex, u.Texture2D), name
        tex.set_editor_property('compression_settings', compression)
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('never_stream', True)
        assert assets.save_loaded_asset(tex, False)
        return tex

    beam = texture('T_JDLowBeam', dipped, u.TextureCompressionSettings.TC_GRAYSCALE)
    texture('T_JDBeamLens', lens, u.TextureCompressionSettings.TC_MASKS)
    for label in ('Projector','Round','RoundN','Halogen','HalogenN','BiLens','BiLensN'):
        source = root/('T_JDBeam'+label+'.png')
        assert source.is_file(), 'Run python3 Scripts/headlamp-textures.py before import'
        task = u.AssetImportTask()
        for key,value in dict(filename=str(source),destination_path=folder,automated=True,
                              replace_existing=True,save=True).items():
            task.set_editor_property(key,value)
        tools.import_asset_tasks([task])
        tex = assets.load_asset(folder+'/'+source.stem)
        assert isinstance(tex,u.Texture2D),source.stem
        compression = u.TextureCompressionSettings
        tex.set_editor_property('compression_settings',compression.TC_NORMALMAP if label.endswith('N') else compression.TC_MASKS)
        tex.set_editor_property('srgb',False)
        tex.set_editor_property('never_stream',True)
        assert assets.save_loaded_asset(tex,False)
    u.log('JD REFLECTOR MASKS READY')
    name = 'M_JDLowBeam'
    if assets.does_asset_exist(folder+'/'+name):
        mat = assets.load_asset(folder+'/'+name)
        lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('material_domain', u.MaterialDomain.MD_LIGHT_FUNCTION)
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    sample = lib.create_material_expression(mat, u.MaterialExpressionTextureSample, -610, 0)
    sample.set_editor_property('texture', beam)
    sample.set_editor_property('sampler_type', u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    square = lib.create_material_expression(mat, u.MaterialExpressionMultiply, -265, 0)
    for pin in ('A', 'B'):
        assert lib.connect_material_expressions(sample, 'R', square, pin)
    assert lib.connect_material_property(square, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    assert assets.save_loaded_asset(mat, False)
    u.log('JD LOW BEAM READY')


if __name__ == '__main__':
    build()
