#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 - <<'PY'
import numpy as np
from PIL import Image
x,y=np.meshgrid(np.linspace(-3.7,3.7,512),np.linspace(-2.1,2.1,512))
def field(x,y,xr,yr,curve):
 return np.exp(-((np.abs(x/xr))**curve+(np.abs(y/yr))**curve))
f=.68*field(x,y,2.21,.83,5)+.2*field(x,y,2.47,1.17,4)
for i in (-1,1):
 for j in (-1,1):
  f+=.59*field(x-i*1.36,y-j*.81,.36,.21,2)
pixels=np.zeros((*x.shape,4),np.uint8)
pixels[:,:,3]=np.minimum(241,f*255).astype('uint8')
Image.fromarray(pixels).save('Data/Lighting/T_JDContact.png')
PY
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
exec "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/JingDrive.uproject" -run=pythonscript "-script=$PWD/Scripts/lighting.py" "-abslog=$PWD/Saved/QA/lighting.log" -NullRHI -NoSound -unattended -NoSplash -stdout -FullStdOutLogOutput
