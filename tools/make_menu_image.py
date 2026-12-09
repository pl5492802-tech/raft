#!/usr/bin/env python3
"""Gera src3d/menu_image.h a partir da arte do menu (1280x720, RGB, base85).
Uso: python3 tools/make_menu_image.py assets/menu_pause.png src3d/menu_image.h menu
     python3 tools/make_menu_image.py assets/settings_menu.png src3d/settings_image.h settings
     python3 tools/make_menu_image.py assets/lobby_menu.png src3d/lobby_image.h lobby
     python3 tools/make_menu_image.py assets/lobby_hi.png src3d/lobby_hi_image.h lobby_hi 320 368   (tira de destaque)
O alfabeto evita aspas, barra invertida e '?' para nao gerar problemas em string C."""
import sys
from PIL import Image
ALPHA=''.join(chr(c) for c in range(35,127) if chr(c) not in '\\?')[:85]
src,dst=sys.argv[1],sys.argv[2]
prefix=sys.argv[3] if len(sys.argv)>3 else 'menu'
IW=int(sys.argv[4]) if len(sys.argv)>4 else 1280
IH=int(sys.argv[5]) if len(sys.argv)>5 else 720
P=prefix.upper()
im=Image.open(src).convert('RGB')
if im.size!=(IW,IH): im=im.resize((IW,IH),Image.LANCZOS)
data=im.tobytes()
assert len(data)%4==0
out=[]
for i in range(0,len(data),4):
    v=int.from_bytes(data[i:i+4],'big')
    s=''
    for _ in range(5):
        s=ALPHA[v%85]+s; v//=85
    out.append(s)
txt=''.join(out)
with open(dst,'w') as f:
    f.write('/* Gerado por tools/make_menu_image.py - nao editar a mao. RGB em base85. */\n')
    f.write('#ifndef RAFT_%s_IMAGE_H\n#define RAFT_%s_IMAGE_H\n'%(P,P))
    f.write('#define %s_IMG_W %d\n#define %s_IMG_H %d\n'%(P,IW,P,IH))
    f.write('#define %s_IMG_ALPHABET "%s"\n'%(P,ALPHA))
    f.write('static const char %s_img_b85[] =\n'%prefix)
    for i in range(0,len(txt),120):
        f.write('"'+txt[i:i+120]+'"\n')
    f.write(';\n#endif\n')
print(len(txt),'chars')
