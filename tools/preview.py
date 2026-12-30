"""Generate an offline settings fixture in .pio for browser smoke tests."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
src = root/"src"
version = re.search(r'DIAL_VERSION "([^"]+)"', (src/"version.h").read_text())[1]
page = (src/"page.h").read_text(encoding="utf8").split('R"DIAL(',1)[1].rsplit(')DIAL"',1)[0]
page = page.replace(')DIAL" DIAL_VERSION R"DIAL(', version)
for url, file in (("controllers.js","controllers.js"),("preset-import.js","preset_import.js")):
    page = page.replace(f'<script src="/{url}"></script>',"<script>"+(src/file).read_text(encoding="utf8")+"</script>")
mock = """<script>
const synthetic={version:3,ssid:'Fixture',apSsid:'Setup',apMode:0,apHidden:false,apChannel:1,
 display:50,ring:50,timeout:30,brightnessStep:5,hueStep:5,reverse:false,presetDelay:450,wakeGroup:true,
 pages:[{id:0},{id:1,host:'example.invalid',enabled:true,all:true,name:'Desk'}]};
const scenes={version:1,revision:0,items:[]};
window.fetch=async(path,opts={})=>{
 if(path==='/library'&&opts.body){
  const a=JSON.parse(opts.body);
  if(a.import)scenes.items.push(...a.import);
  if(a.edit)scenes.items[a.index]=a.edit;
  if(a.replace)scenes.items=a.replace;
  scenes.revision++;
 }
 if(path==='/settings'&&opts.body)window.submitted=JSON.parse(opts.body);
 const routes={'/settings':synthetic,'/device':{multiple:true,url:'Example'},'/library':scenes,
 '/discover':[{ip:'192.0.2.1',name:'Shelf'}],'/controllers':[],'/diagnostics':{online:1},'/status':'Simulation'};
 if(!(path in routes))throw Error('Offline fixture');
 return Response.json(routes[path]);
};
</script>"""
out = root/".pio/preview"
out.mkdir(parents=True,exist_ok=True)
(out/"index.html").write_text(page.replace("<script>",mock+"<script>",1),encoding="utf8")
