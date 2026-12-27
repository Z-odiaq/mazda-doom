from PIL import Image, ImageDraw, ImageFont
import glob,sys
f=[x for x in glob.glob('/usr/share/fonts/**/*.ttf',recursive=True) if 'DejaVuSans-Bold.' in x or 'LiberationSans-Bold.' in x][0]
def strip(items):
    im=Image.new('RGB',(80,480),(16,14,14)); d=ImageDraw.Draw(im); y=0
    for name,h,col in items:
        d.rounded_rectangle((4,y+4,75,y+h-5),10,fill=col,outline=(120,110,100),width=2)
        ft=ImageFont.truetype(f,20 if len(name)<5 else 15)
        d.text((40,y+h/2),name,font=ft,fill=(240,230,215),anchor='mm'); y+=h
    return im
L=strip([('EXIT',120,(70,30,30)),('MENU',120,(45,42,40)),('MAP',120,(45,42,40)),('GUN',120,(45,42,40))])
R=strip([('USE',160,(45,60,45)),('FIRE',320,(120,24,20))])
o=open('doom/car_buttons.h','w')
for n,im in(('car_left',L),('car_right',R)):
    px=list(im.getdata()); o.write('static const uint16_t %s[80*480]={%s};\n'%(n,','.join(str((r>>3)<<11|(g>>2)<<5|b>>3) for r,g,b in px)))
