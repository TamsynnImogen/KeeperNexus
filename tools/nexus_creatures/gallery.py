"""Write an offline art and model index in the deliverable."""
from roster import MODELS, PACK
import json
names={c:name.replace('_',' ') for c,(name,h) in MODELS.items()}
names['maiden']='Maiden of the Nest'
page="""<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width, initial-scale=1">
<title>Keeper Nexus • Creature studies</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#14151a;color:#e9ddcb;font:15px system-ui}
main{max-width:1650px;margin:auto;padding:2vw}header,nav,footer{display:flex;align-items:center;gap:10px;flex-wrap:wrap}
header{justify-content:space-between;border-bottom:1px solid #715638;padding-bottom:15px}
strong{color:#dfb581;letter-spacing:.2em;font-size:14px}h1{font:32px Georgia;margin:18px 0}
button,a{cursor:pointer;background:#24252c;border:1px solid #423e3a;border-radius:5px;padding:9px 14px;color:inherit;text-decoration:none;font:inherit}
button:hover,a:hover,button[aria-pressed=true]{border-color:#e7bd82;color:#fedba8;background:#3a3029}
#large{display:block;background:#1b1c22;padding:0;border:none}
#large img{display:block;width:100%;height:min(64vh,54vw);object-fit:contain}
footer{padding-top:14px;color:#bfb6ad}footer span{margin-left:auto}
#list{display:grid;grid-template-columns:repeat(auto-fill,minmax(164px,1fr));gap:10px;margin-top:22px}
#list button{padding:6px 6px 10px}#list img{width:100%;height:100px;object-fit:cover;display:block;margin-bottom:7px}
</style><main><header><strong>KEEPER NEXUS</strong><nav><a href="Creature Reel.mp4">Animation reel</a>
<a href="Idle.jpg">Roster</a><a href="Roster.csv">Mesh statistics</a></nav></header>
<header><h1></h1><nav><button id=prev aria-label=Previous>←</button><button id=art>Concept</button>
<button id=ref>Sprites</button><button id=mesh>Model</button><button id=next aria-label=Next>→</button></nav></header>
<a id=large target=_blank><img id=hero></a>
<footer><a id=glb>GLB</a><a id=blend>Blender</a><a id=albedo>Colour</a><a id=normal>Normal</a><a id=orm>ORM</a>
<span>Use ← → to browse · Click the image for full resolution</span></footer>
<div id=list></div></main>
<script>
const names=NAMES,rows=Object.keys(names),get=id=>document.getElementById(id)
let i=Math.max(0,rows.indexOf(location.hash.slice(1)||'druid')),mode=0;
function render(){
 i=(i+rows.length)%rows.length
 const c=rows[i],file=['Concept Art/'+c+'.png','References/'+c+'.png','Views/'+c+'.jpg'][mode]
 document.querySelector('h1').textContent=names[c]+'   ·   '+(i+1)+' / '+rows.length
 get('hero').src=get('large').href=file
 get('hero').alt=names[c];get('glb').href='GLB/'+c+'.glb';get('blend').href='Blender/'+c+'.blend'
 for (let s of ['normal','orm','colour'])get(s==='colour'?'albedo':s).href='Textures/'+c+'_'+s+'.png'
 Array.from(get('list').children).forEach((b,j)=>b.setAttribute('aria-pressed',i===j))
 ;['art','ref','mesh'].forEach((s,j)=>get(s).setAttribute('aria-pressed',mode===j))
}
rows.forEach((c,j)=>{let b=document.createElement('button'),p=new Image();p.loading='lazy';p.src='Views/'+c+'.jpg';b.append(p,names[c]);b.onclick=()=>{i=j;render();scrollTo(0,0)};get('list').append(b)})
;['art','ref','mesh'].forEach((s,j)=>get(s).onclick=()=>{mode=j;render()})
get('prev').onclick=()=>{i--;render()};get('next').onclick=()=>{i++;render()}
onkeydown=e=>{if(e.key==='ArrowRight')get('next').click();if(e.key==='ArrowLeft')get('prev').click()}
render()
</script></html>"""
(PACK/'Review.html').write_text(page.replace('NAMES',json.dumps(names)))
