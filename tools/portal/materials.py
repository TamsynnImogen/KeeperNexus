"""Veined volcanic rock, burnished orbit rings and oxidised reliquaries."""
from pathlib import Path
import runpy
import numpy as np

common=runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                      init_globals={'room':'portal','seed':9815})
x,y,noise,ramp,write,studio_material=(common[k] for k in ('x','y','noise','ramp','write','studio_material'))
paints = [(53,49,64),(69,66,78),(75,76,92),(92,87,100),(126,122,131),
          (84,41,62),(53,51,65),(26,24,34),(194,123,54),(239,181,98),
          (20,140,180),(119,74,48),(53,47,65),(79,56,86),(25,171,192),(71,216,231)]
slot = (x*4).astype(int)+4*(3-(y*4).astype(int))
metal = np.isin(slot,[6,8,9,11])
glass = np.isin(slot,[10,14,15])
cloud = noise(13)*.54+noise(31)*.33+noise(74)*.14
fine = noise(139)*.43+noise(326)*.22
vein = np.exp(-np.square((noise(16)+cloud*.63+fine*.14)/.115))
striations = np.cos(77*x-187*y+7.9*cloud+fine)
spall = ramp(.48,1.06,fine-cloud*.21)
patina = ramp(.53,1.46,cloud+.41*fine)*metal*(slot!=9)
tone = np.where(metal,.094*cloud+.055*fine,.133*cloud+.11*fine+.058*striations-.19*spall)
colour = np.array(paints)[slot]/255.*(1+tone[:,:,None])
colour += np.array([.042,.061,.081])*(vein*~metal)[:,:,None]
colour += np.array([-.34,.07,.112])*patina[:,:,None]
height = np.where(metal,.18*cloud+.109*fine-.26*patina,
                  .94*cloud+.39*striations+.24*fine+.29*vein-.69*spall)
rough = np.where(metal,np.where(slot==9,.29,.42),np.where(slot==12,.43,.69))
rough = np.clip(rough+.066*cloud+.068*fine+.16*patina,.25,.93)
write('portal',colour,np.where(glass,.08*fine,height),1-.23*spall-.16*patina,
      np.where(glass,.19,rough),metal*.95)
