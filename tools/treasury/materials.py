"""Slate flooring, leather, walnut and worn vault metalwork."""
from pathlib import Path
import runpy
import numpy as np

common=runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                      init_globals={'room':'treasury','seed':2741})
x,y,noise,ramp,write,studio_material=(common[k] for k in ('x','y','noise','ramp','write','studio_material'))
rows = [(-1.5,-.58,.67,1.5), (-1.5,.08,1.5), (-1.5,-.39,.497,1.5)]
# Slab UVs cover the whole sheet, matching the block courses in model.py.
# A wide concave bed, chipped shoulders and a narrower arris catch grazing light.
def paving():
    u,v = 3*x-1.5,3*y-1.5
    joint,face = np.zeros_like(u),np.zeros_like(u)
    tones = iter([.95,1.09,.82,1.01,.91,1.07,.88,1.])
    for row,breaks in enumerate(rows):
        for a,b in zip(breaks,breaks[1:]):
            dx,dy = np.minimum(u-a,b-u),.5-abs(v+1-row)
            mask = (dx>=0)&(dy>=0)
            joint[mask] = np.minimum(np.minimum(dx,dy),(.72*(dx+dy-.063)))[mask]
            face[mask] = next(tones)
    rock = noise(13)*.55+noise(32)*.34+noise(59)*.19
    grit = noise(115)*.61+noise(226)*.35+noise(468)*.21
    pits = ramp(.79,1.46,grit+.38*rock)
    chips = ramp(.6,1.75,noise(57)+grit*.44)
    d = joint-.005*grit-.023*chips
    bevel = ramp(.003,.04,d)
    lip = np.exp(-((d-.041)/.022)**2)
    vein = ramp(.54,1.25,abs(rock))*np.exp(-((noise(12)+.09*grit)/.122)**2)
    relief = 4.9*bevel+rock*1.32+.27*grit-.86*pits-.65*vein
    tone = face*(.62+.38*bevel)*(.99+.13*rock+.045*grit-.14*pits-.09*vein)+.29*lip
    colour = np.array([.334,.329,.353])*tone[:,:,None]
    colour += np.array([.064,.031,-.012])*ramp(.26,1.01,rock+grit*.24)[:,:,None]
    ao = (.48+.52*ramp(-.007,.061,d))*(1-.24*pits-.12*vein)
    rough = np.clip(.68-.22*lip+.064*grit+.088*rock,.46,.95)
    write('floor',colour,relief,ao,rough,np.zeros_like(u))

def fittings():
    # Stone, oxblood leather, wrought iron, gold, enamel, bronze and walnut.
    paints = [(63,60,64),(82,79,83),(73,72,80),(99,94,92),(125,118,108),
              (139,49,41),(64,56,53),(25,22,25),(215,144,53),(251,192,95),
              (176,33,22),(109,72,49),(104,50,30),(70,47,35),(156,100,42),(91,86,91)]
    slot = (x*4).astype(int)+4*(3-(y*4).astype(int))
    leather,wood = slot==5,slot==12
    metal = np.isin(slot,[6,8,9,11,14])
    mottling = .53*noise(21)+.33*noise(55)+.22*noise(113)
    grain = .52*noise(185)+.29*noise(402)
    pitting = ramp(.56,1.26,grain+.38*mottling)
    # Broad flow lines interrupted by the finer grain of walnut.
    fibres = np.sin(y*827+np.sin(65*x+17*y)*1.6+3.7*noise(30,.2))
    cuts = ramp(.95,1.75,noise(352,.087)+grain*.36)
    grainwood = .51*fibres+.72*noise(153,.14)
    texture = .17*mottling+.076*grain-.18*pitting
    texture = np.where(metal,.087*mottling+.049*grain-.11*cuts,texture)
    texture = np.where(wood,.23*grainwood+.075*mottling,texture)
    colour = np.array(paints)[slot]/255.*(1+texture[:,:,None])
    relief = .64*mottling+.18*grain-.62*pitting
    relief = np.where(metal,relief*.37-.24*cuts,relief)
    relief = np.where(wood,grainwood*.37,relief)
    relief = np.where(leather,.43*noise(43)+.43*grain-.34*pitting,relief)
    rough = np.where(metal,np.where(slot==9,.29,.41),np.where(leather,.58,.73))
    rough = np.clip(rough+.054*mottling+.05*grain+.1*cuts,.26,.94)
    write('fittings',colour,relief,1-.25*pitting-.14*cuts,rough,metal*.94)

paving()
fittings()
