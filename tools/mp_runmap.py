import sys; sys.path.insert(0,'/home/claude/work/dppt/mp')
import world,struct,json
from PIL import Image
import numpy as np
def render_region(m,cells,aid,S=4,pad=0):
    x0=min(c[0] for c in cells)-pad; x1=max(c[0] for c in cells)+pad; y0=min(c[1] for c in cells)-pad; y1=max(c[1] for c in cells)+pad
    out=np.zeros(((y1-y0+1)*32*S,(x1-x0+1)*32*S,4),np.uint8)
    for cy in range(max(y0,0),min(y1,m['h']-1)+1):
        for cx in range(max(x0,0),min(x1,m['w']-1)+1):
            lid=m['land'][cy*m['w']+cx]
            if lid==0xFFFF: continue
            im=world.render_chunk(lid,aid,S)
            world.render_props(im,lid,aid,S)
            out[(cy-y0)*32*S:(cy-y0+1)*32*S,(cx-x0)*32*S:(cx-x0+1)*32*S]=im
    return out,(x0,y0)
if __name__=='__main__':
    hdr=[l.strip() for l in open('/home/claude/pret/pokeplatinum/generated/map_headers.txt') if l.strip()]
    m=world.matrix(0); H=hdr.index('MAP_HEADER_JUBILIFE_CITY')
    cells=[(i%m['w'],i//m['w']) for i,h in enumerate(m['heads']) if h==H]
    out,_=render_region(m,cells,6,4,0)
    Image.fromarray(out).save('/tmp/jub2.png')
