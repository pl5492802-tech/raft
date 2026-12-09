#!/usr/bin/env python3
"""Arte do menu JOGAR (CARREGAR JANGADA / CRIAR JANGADA / VOLTAR) -> assets/play_menu.png (1280x720).
A imagem original vem com o 1o botao brilhando; aqui o contorno/brilho dele e' substituido pela moldura do 2o botao,
e o destaque dourado e' desenhado pelo jogo no botao escolhido.
Uso: python3 tools/make_play.py original.png"""
import sys
import numpy as np
from PIL import Image
from scipy import ndimage as ndi
a=np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(np.float32)
H,W,_=a.shape
DY=107
y0,y1,x0,x1=336,452,584,1092      # area do botao 1 com o brilho
ix0,ix1,iy0,iy1=606,1064,358,432  # miolo (icone e texto) preservado
src=a[y0+DY:y1+DY,x0:x1]
dst=a[y0:y1,x0:x1].copy()
mask=np.ones(dst.shape[:2],np.float32)
mask[iy0-y0:iy1-y0,ix0-x0:ix1-x0]=0
mask=ndi.gaussian_filter(mask,3.0)
mask=np.clip(mask*1.6,0,1)[...,None]
a[y0:y1,x0:x1]=dst*(1-mask)+src*mask
im=Image.fromarray(np.clip(a,0,255).astype(np.uint8)).resize((1280,720),Image.LANCZOS)
im.save('assets/play_menu.png')
