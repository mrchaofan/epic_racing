"""Verify original author checksums for selected CC0 Poly Haven texture sources."""
import json,subprocess,concurrent.futures as futures,hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[1]/'Data'/'CityReference'
root.mkdir(exist_ok=True)
def fetch(url):return subprocess.check_output(['curl','-sfL','--retry','1','--max-time','22',url])
def item(name):
 data=json.loads(fetch('https://api.polyhaven.com/files/'+name))
 src=data['tonemapped'] if 'tonemapped' in data else data['Diffuse']['1k']['jpg']
 path=root/(name+'.jpg')
 body=path.read_bytes() if path.exists() else fetch(src['url'])
 assert hashlib.md5(body).hexdigest()==src['md5'],name
 path.write_bytes(body)
 print(name,len(body),flush=True)
 return {'asset':name,'authors':authors[name]['authors'],'source':src['url'],'md5':src['md5'],'license':'CC0 1.0','date':'2026-12-16'}
authors={}
for kind in ['hdris','textures']:
 authors.update(json.loads(fetch('https://api.polyhaven.com/assets?t='+kind)))
names=['modern_buildings','modern_evening_street','decor_shop','comfy_cafe','newman_lobby','warm_restaurant','concrete_tile_facade','rectangular_facade_tiles','dark_brick_wall','pavement_05']
with futures.ThreadPoolExecutor(8) as ex:
 jobs=[ex.submit(item,n) for n in names]
 results=[]
 for job in jobs:
  try: results.append(job.result())
  except Exception as exc:print(exc)
(root/'sources.json').write_text(json.dumps(results,indent=2,ensure_ascii=False))
