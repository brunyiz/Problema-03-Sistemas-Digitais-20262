from PIL import Image
from pathlib import Path
import numpy as np,re
r=Path(__file__).resolve().parent; (r/'preview').mkdir(exist_ok=True)
# Paleta exata expandida pela ram_paleta.v.
palette=np.array([(((i>>5)<<5)|((i>>5)<<2)|((i>>5)>>1), (((i>>2)&7)<<5)|(((i>>2)&7)<<2)|(((i>>2)&7)>>1), (i&3)*85) for i in range(256)],dtype=np.uint8)
levels=palette[np.arange(8)*32,0].astype(int)
def quantize(im):
 a=np.asarray(im).astype(int)
 rr=np.abs(a[:,:,0,None]-levels).argmin(axis=2)
 gg=np.abs(a[:,:,1,None]-levels).argmin(axis=2)
 bb=np.abs(a[:,:,2,None]-np.array([0,85,170,255])).argmin(axis=2)
 return ((rr<<5)|(gg<<2)|bb).astype(np.uint8)
source=Image.open(r/'assets/cenario_origem.png').convert('RGB')
# Reespalha os elementos do cenario quadrado em 4:3 sem deformar arvores.
# Os 2 pixels externos de grama casam no scroll ciclico.
rgb = np.asarray(source.resize((240,240),Image.Resampling.NEAREST)).astype(int)
cores, quantidade = np.unique(rgb.reshape(-1,3),axis=0,return_counts=True)
grama = cores[quantidade.argmax()]
origem = quantize(Image.fromarray(rgb.astype(np.uint8)))
grama_cod = int(quantize(Image.new('RGB',(1,1),tuple(grama)))[0,0])
game = np.full((240,320),grama_cod,dtype=np.uint8)
pendentes = set(zip(*np.nonzero(np.max(np.abs(rgb-grama),axis=2)>16)))
while pendentes:
 inicio = min(pendentes)
 pendentes.remove(inicio)
 pixels = [inicio]
 for y,x in pixels:
  for dy,dx in ((-1,-1),(-1,0),(-1,1),(0,-1),(0,1),(1,-1),(1,0),(1,1)):
   viz = (y+dy,x+dx)
   if viz in pendentes:
    pendentes.remove(viz)
    pixels.append(viz)
 ys,xs = zip(*pixels)
 # Desloca a figura inteira pelo centro; nao amplia a figura.
 tx = min(max(round((min(xs)+max(xs))/6), 2-min(xs)),317-max(xs))
 ty = min(max(0,2-min(ys)),237-max(ys))
 for y,x in pixels:
  game[y+ty,x+tx] = origem[y,x]
menu=quantize(Image.open(r/'assets/menu_origem.jpg').convert('RGB').resize((320,240),Image.Resampling.NEAREST))
# Somente logo e fundo na ROM: botoes e letras pertencem a poligonos/sprites.
sky=int(menu[0,0]);menu[174:,:]=sky
allpixels=np.concatenate((game.reshape(-1),menu.reshape(-1)))
def mif(path,data):path.write_text(f'WIDTH=8;\nDEPTH={len(data)};\nADDRESS_RADIX=UNS;\nDATA_RADIX=HEX;\nCONTENT BEGIN\n'+''.join(f'{i} : {int(v):02X};\n' for i,v in enumerate(data))+'END;\n')
mif(r/'src/background_pixels.mif',allpixels)
# O indice da ROM corresponde ao nome de cada PNG do pacote sprites_p03.
# 00 e reservado para pixels transparentes; preto opaco usa o tom escuro 20.
p=r/'src/sprites_p03_v01.mif'
data = np.zeros(34 * 256,dtype=np.uint8)
for arquivo in sorted((r/'assets/sprites_p03').glob('*.png')):
 i = int(arquivo.stem)
 sprite = Image.open(arquivo).convert('RGBA')
 assert sprite.size == (16,16) and 0 <= i <= 25
 tile = quantize(sprite.convert('RGB'))
 tile[tile==0] = 0x20
 tile[np.asarray(sprite)[:,:,3]<128] = 0
 data[i*256:(i+1)*256] = tile.reshape(-1)
# Letras do menu vao para 26..33, sem sobrescrever os PNGs.
font={'P':['11110','10001','10001','11110','10000','10000','10000'], 'L':['10000','10000','10000','10000','10000','10000','11111'], 'A':['01110','10001','10001','11111','10001','10001','10001'], 'Y':['10001','10001','01010','00100','00100','00100','00100'], 'E':['11111','10000','10000','11110','10000','10000','11111'], 'X':['10001','10001','01010','00100','01010','10001','10001'], 'I':['11111','00100','00100','00100','00100','00100','11111'], 'T':['11111','00100','00100','00100','00100','00100','00100']}
for i,c in enumerate('PLAYEXIT'):
 tile=np.zeros((16,16),dtype=np.uint8)
 for y,row in enumerate(font[c]):
  for x,v in enumerate(row):
   if v=='1':tile[1+y*2:3+y*2,3+x*2:5+x*2]=255
 data[(26+i)*256:(27+i)*256]=tile.reshape(-1)
mif(p,data)
# Previa reconstruida dos bytes da memoria; composicao das camadas de menu.
preview=menu.copy();preview[176:232,8:136]=0x10;preview[176:232,200:312]=0x49
for i in range(8):
 x=36+18*i if i<4 else 224+18*(i-4)
 tile=data[(26+i)*256:(27+i)*256].reshape(16,16)
 region=preview[196:212,x:x+16];region[tile!=0]=tile[tile!=0]
for name,a in [('cenario_exato',game),('menu_exato',preview)]:
 out=Image.fromarray(palette[a]);out.save(r/f'preview/{name}_320x240.png');out.resize((960,720),Image.Resampling.NEAREST).save(r/f'preview/{name}_ampliado.png')
# MIF round trip comparacao exata byte a byte.
back=np.array([int(v,16) for a,v in re.findall(r'^(\d+) : ([0-9A-F]{2});', (r/'src/background_pixels.mif').read_text(),re.M)],dtype=np.uint8)
assert np.array_equal(back,allpixels)
assert np.array_equal(game[0],game[-1]) and np.array_equal(game[:,0],game[:,-1])
print('153600 bytes RGB332; preview=MIF; bordas verificadas; PNGs e letras preservados em slots separados.')

# Checa fundos conectados nas quatro bordas e padroes exigidos.
assert np.all(game[[0,-1]]==grama_cod) and np.all(game[:,[0,-1]]==grama_cod)
assert all(np.count_nonzero(data[i*256:(i+1)*256]) > 0 for i in (0,1,13,14,15,24,25,*range(26,34)))
