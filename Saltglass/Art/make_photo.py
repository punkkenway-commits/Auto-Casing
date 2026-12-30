#!/usr/bin/env python3
"""Packs photographed surfaces of ambientCG.com (CC0) into the five pictures of Photo/. They tile.

Red, green  slopes     Blue  roughness     Alpha  brightness     (the last two against their mean)

Usage: python3 make_photo.py <folder with the downloaded <asset>_1K-JPG.zip, named <asset>.zip> Photo
Needs numpy and Pillow. The game does not run this; the finished pictures are in the repository.
"""
import io,sys,zipfile
import numpy as np
from PIL import Image
src,out=sys.argv[1:3]
def blur(a,r): # wraps round, so the result still tiles
    f=np.fft.fft2(a); n=a.shape[0]; k=np.fft.fftfreq(n)*n
    g=np.exp(-(k[:,None]**2+k[None,:]**2)/(2*r*r)); return np.real(np.fft.ifft2(f*g))
for name,asset in (('Tarmac','Asphalt031'),('Concrete','Concrete042A'),('Steel','Metal055A'),('Rock','Rock030'),('Sand','Ground080')):
    z=zipfile.ZipFile('%s/%s.zip'%(src,asset)); get=lambda k: np.asarray(Image.open(io.BytesIO(z.read('%s_1K-JPG_%s.jpg'%(asset,k)))).convert('RGB'),dtype=np.float32)/255
    c,n,r=get('Color'),get('NormalDX'),get('Roughness')[...,0]
    try: ao=get('AmbientOcclusion')[...,0]
    except KeyError: ao=1.0
    lum=(c**2.2)@np.array([.3,.59,.11])*(0.4+0.6*ao)
    lum=lum/(0.35*lum.mean()+0.65*blur(lum,3.0)) # takes out broad patches, which would show the tiling
    a=np.clip(lum/lum.mean()*0.5,0,1); b=np.clip(r-r.mean()+0.5,0,1)
    p=np.dstack([n[...,0],n[...,1],b,a]); im=Image.fromarray((p*255+.5).astype(np.uint8),'RGBA'); im.save('%s/%s.png'%(out,name),optimize=True)
    print(name,asset,im.size,'normal spread',n[...,:2].std().round(3),'brightness spread',a.std().round(3),'roughness mean',r.mean().round(2))
