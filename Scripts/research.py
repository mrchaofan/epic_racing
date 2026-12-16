"""Verify the reference index only. Never imports any page assets into the game."""
import re,subprocess,concurrent.futures
from html import unescape
urls=[
'https://www.bmw-m.com/en/topics/magazine-article-pool/bmw-m3-gtr-strassenversion.html',
'https://dev.epicgames.com/documentation/en-us/unreal-engine/how-to-set-up-vehicles-in-unreal-engine',
'https://dev.epicgames.com/documentation/en-us/unreal-engine/enhanced-input-in-unreal-engine',
'https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine',
'https://forza.net/news/forza-motorsport-accessibility',
'https://support.forzamotorsport.net/hc/en-us/articles/20964254277267-Forza-Motorsport-Accessibility-Features',
'https://www.ea.com/games/need-for-speed/need-for-speed-unbound/news/under-the-hood-driving-effects',
'https://www.zaha-hadid.com/architecture/wangjing-soho/',
'https://www.taikoolisanlitun.com/',
'https://www.openstreetmap.org/#map=14/39.9367/116.4554',
'https://sketchfab.com/search?features=downloadable&q=m3%20e46&type=models',
'https://polyhaven.com/license',
'https://www.bmwgroup-classic.com/en/history/historic-modeloverview-bmw.html'
]
def read(url):
    p=subprocess.run(['curl','--max-time','18','-LA','Mozilla/5.0','-sS','-w','%{http_code}',url],capture_output=True)
    page=p.stdout.decode(errors='ignore')
    title=re.search('<title[^>]*>(.*?)</title>',page,re.DOTALL|re.I)
    return (url,page[-3:],unescape(title[1]).strip()[:140] if title else p.stderr.decode()[:120])
if __name__=='__main__':
    with concurrent.futures.ThreadPoolExecutor(max_workers=5) as pool:
        for result in pool.map(read,urls):print(*result)
