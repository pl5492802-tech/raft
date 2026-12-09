#!/usr/bin/env python3
"""Monta a arte do lobby (JOGAR/ONLINE/CONFIGURACOES/SAIR DO JOGO) a partir da imagem original 1402x1122.
Saidas: assets/lobby_menu.png (1280x720, todos os botoes escuros) e assets/lobby_hi.png (4 botoes azuis empilhados).
Uso: python3 tools/make_lobby.py original.png"""
import sys
import numpy as np
from PIL import Image
from scipy import ndimage as ndi
src=sys.argv[1]
orig=np.asarray(Image.open(src).convert('RGB')).astype(np.float32)
H,W,_=orig.shape
BTN=[(480,566),(578,661),(678,763),(778,861)]   # linhas (y) de cada botao na imagem original
X0,X1=44,390
BLUE=np.array([10,103,152],np.float32); DARK=np.array([8,11,12],np.float32); WHITE=np.array([255,255,255],np.float32)
def shape_mask(rect,kind):
    y0,y1=rect; sub=orig[y0-8:y1+8,X0:X1]
    r,g,b=sub[...,0],sub[...,1],sub[...,2]
    lum=sub.mean(2)
    if kind=='blue': m=(b-r)>70
    else: m=(lum<48)&((sub.max(2)-sub.min(2))<30)
    m=ndi.binary_closing(m,iterations=3)
    m=ndi.binary_fill_holes(m)
    lab,n=ndi.label(m)
    if n>1:
        sizes=ndi.sum(m,lab,range(1,n+1)); m=lab==(1+int(np.argmax(sizes)))
    return m
def to_blue(rect,m):   # botao escuro -> azul (texto branco continua branco)
    y0,y1=rect; out=orig.copy(); sub=out[y0-8:y1+8,X0:X1]
    t=np.clip((sub.mean(2)-12.0)/230.0,0,1)[...,None]
    new=(1-t)*BLUE+t*WHITE
    mm=ndi.binary_dilation(m,iterations=1)[...,None]
    sub[:]=np.where(mm,new,sub); return out
def to_dark(rect,m):   # botao azul -> escuro
    y0,y1=rect; out=orig.copy(); sub=out[y0-8:y1+8,X0:X1]
    t=np.clip((sub[...,0]-12.0)/230.0,0,1)[...,None]
    new=(1-t)*DARK+t*WHITE
    mm=m[...,None]
    sub[:]=np.where(mm,new,sub); return out
# base: JOGAR escuro; botoes escuros mantidos
mj=shape_mask(BTN[0],'blue')
base=to_dark(BTN[0],mj)
his=[]
for i in range(4):
    if i==0: his.append(orig.copy()); continue
    m=shape_mask(BTN[i],'dark')
    his.append(to_blue(BTN[i],m))
# recorte 16:9 + escala
S=1280.0/W; CY=150
def frame(a):
    im=Image.fromarray(np.clip(a,0,255).astype(np.uint8)).crop((0,CY,W,CY+round(W*9/16)))
    return im.resize((1280,720),Image.LANCZOS)
fb=frame(base)
# selo "A SELECIONAR" e "VERSAO 1.0" vindos da parte cortada
og=Image.fromarray(orig.astype(np.uint8))
badge=og.crop((20,1034,208,1090)); bw,bh=round(188*S),round(56*S)
badge=badge.resize((bw,bh),Image.LANCZOS)
mask=Image.new('L',badge.size,0)
from PIL import ImageDraw
ImageDraw.Draw(mask).rounded_rectangle((0,0,bw-1,bh-1),radius=bh//4,fill=255)
fb.paste(badge,(14,720-bh-14),mask)
ver=og.crop((1280,1084,1384,1112)); vw,vh=round(104*S),round(28*S)
ver=ver.resize((vw,vh),Image.LANCZOS)
vm=Image.new('L',ver.size,0); ImageDraw.Draw(vm).rectangle((6,4,vw-7,vh-5),fill=255)
from PIL import ImageFilter
vm=vm.filter(ImageFilter.GaussianBlur(4))
fb.paste(ver,(1280-vw-14,720-vh-14),vm)
fb.save('assets/lobby_menu.png')
# tira de destaque
RW,RH=320,92
rects=[]
sheet=Image.new('RGB',(RW,RH*4))
for i,(y0,y1) in enumerate(BTN):
    fi=frame(his[i])
    cy=((y0+y1)/2-CY)*S
    rx0=round(X0*S); ry0=round(cy-RH/2)
    sheet.paste(fi.crop((rx0,ry0,rx0+RW,ry0+RH)),(0,i*RH))
    rects.append((rx0,ry0,rx0+RW,ry0+RH))
sheet.save('assets/lobby_hi.png')
print('rects',rects)
