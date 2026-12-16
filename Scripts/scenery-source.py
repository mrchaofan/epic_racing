"""Cache CC0 photo and surface references together with author checksums."""
import json,concurrent.futures,hashlib,subprocess
from pathlib import Path
directory=Path(__file__).resolve().parents[1]/'Data/Scenery'
directory.mkdir(parents=True,exist_ok=True)
def get(url):
    return subprocess.check_output(['curl','-sfL','--retry','3','--max-time','48',url])
def meta(key):
    return json.loads(get('https://api.polyhaven.com/files/'+key))
def item(name):
    files=meta(name)
    keys=['tonemapped'] if 'tonemapped' in files else (['leaves_diff','leaves_alpha'] if name=='tree_small_02' else ['nor_dx','Rough']+(['Diffuse'] if name in ['chinese_hackberry_bark','aerial_grass_rock'] else []))
    manifest=[]
    for k in keys:
        file=files[k] if k=='tonemapped' else files[k]['1k']['jpg']
        filename=directory/(name+'_'+k+'.jpg')
        data=filename.read_bytes() if filename.exists() else get(file['url'])
        assert hashlib.md5(data).hexdigest()==file['md5']
        filename.write_bytes(data)
        manifest.append(dict(file=filename.name,url=file['url'],md5=file['md5'],author=authors[name]['authors'],license='CC0 1.0'))
        print(filename.name,len(data),flush=True)
    return manifest
surfaces=['tree_small_02','chinese_hackberry_bark','pavement_05','concrete_tile_facade','rectangular_facade_tiles','dark_brick_wall','aerial_grass_rock']
photos=['shudu_lake','shanghai_riverside']
authors={}
with concurrent.futures.ThreadPoolExecutor(9) as ex:
    for index in ex.map(lambda kind:json.loads(get('https://api.polyhaven.com/assets?t='+kind)),['textures','hdris','models']):
        authors.update(index)
    jobs=[ex.submit(item,n) for n in surfaces+photos]
    res=[]
    for job in jobs:
        try:res.extend(job.result())
        except Exception as e:print(repr(e))
(directory/'sources.json').write_text(json.dumps(res,indent=2,ensure_ascii=False))
