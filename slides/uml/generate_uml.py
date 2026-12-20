from pathlib import Path
from html import escape
import xml.etree.ElementTree as ET

OUT = Path(__file__).resolve().parent
W, H = 2400, 1350
parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">', '<rect width="2400" height="1350" fill="white"/>']
mx = ET.Element('mxfile', host='app.diagrams.net')
diagram = ET.SubElement(mx, 'diagram', name='Ключевые классы')
model = ET.SubElement(diagram, 'mxGraphModel', page='1', pageWidth=str(W), pageHeight=str(H), grid='1', gridSize='10')
root = ET.SubElement(model, 'root')
ET.SubElement(root, 'mxCell', id='0')
ET.SubElement(root, 'mxCell', id='1', parent='0')
nodes = {}

def text(x,y,value,size=24,color='#000000',bold=False,italic=False,center=False):
    parts.append(f'<text x="{x}" y="{y}" font-family="Liberation Serif,Times New Roman,serif" font-size="{size}" fill="{color}" font-weight="{"bold" if bold else "normal"}" font-style="{"italic" if italic else "normal"}" text-anchor="{"middle" if center else "start"}">{escape(value)}</text>')

def box(key,x,y,w,name,lines=(),abstract=False,color='#ffffff'):
    h=78+len(lines)*31
    nodes[key]=(x,y,w,h)
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="white" stroke="#000000" stroke-width="2"/>')
    parts.append(f'<rect x="{x+1}" y="{y+1}" width="{w-2}" height="55" fill="{color}"/>')
    parts.append(f'<path d="M{x},{y+56} H{x+w}" stroke="#000000" stroke-width="2"/>')
    text(x+w/2,y+36,name,25,bold=True,italic=abstract,center=True)
    for i,line in enumerate(lines): text(x+15,y+85+i*31,line,23)
    label=f'<b>{escape(name)}</b>'
    if abstract: label='<i>'+label+'</i>'
    label+='<hr>'+ '<br>'.join(escape(l) for l in lines)
    cell=ET.SubElement(root,'mxCell',id=key,value=label,vertex='1',parent='1',style=f'rounded=0;whiteSpace=wrap;html=1;align=left;verticalAlign=top;spacing=12;fontFamily=Times New Roman;fontSize=23;fillColor={color};strokeColor=#000000;strokeWidth=2;')
    ET.SubElement(cell,'mxGeometry',x=str(x),y=str(y),width=str(w),height=str(h),attrib={'as':'geometry'})

def edge(a,b,pts,kind='dependency',label='',labelpos=None):
    points=[tuple(p) for p in pts]
    path='M'+' L'.join(f'{x},{y}' for x,y in points)
    if a == 'dv' and b == 'impl':
        path='M1820,759 L1820,805 L1494,805 Q1480,779 1466,805 L1100,805 L1100,850'
    dashed=' stroke-dasharray="9 7"' if kind=='dependency' else ''
    parts.append(f'<path d="{path}" fill="none" stroke="#000000" stroke-width="2.5"{dashed}/>')
    import math
    x,y=points[-1]; px,py=points[-2]; d=math.hypot(x-px,y-py); ux,uy=(x-px)/d,(y-py)/d
    def pt(back,side): return (x-ux*back-uy*side,y-uy*back+ux*side)
    if kind=='inheritance':
        p=[(x,y),pt(19,10),pt(19,-10)]
        parts.append('<polygon points="'+' '.join(f'{u},{v}' for u,v in p)+'" fill="white" stroke="#000000" stroke-width="2.5"/>')
    else:
        l=pt(15,7);r=pt(15,-7)
        parts.append(f'<path d="M{l[0]},{l[1]} L{x},{y} L{r[0]},{r[1]}" fill="none" stroke="#000000" stroke-width="2.5"/>')
    if kind=='aggregation':
        x0,y0=points[0];nx,ny=points[1]; d=math.hypot(nx-x0,ny-y0);u,v=(nx-x0)/d,(ny-y0)/d
        p=[(x0,y0),(x0+u*12-v*7,y0+v*12+u*7),(x0+u*24,y0+v*24),(x0+u*12+v*7,y0+v*12-u*7)]
        parts.append('<polygon points="'+' '.join(f'{u},{v}' for u,v in p)+'" fill="white" stroke="#000000" stroke-width="2.5"/>')
    if label and labelpos:
        lx,ly=labelpos
        text(lx,ly,label,21,color='#000000')
    style='endArrow=block;endFill=0;' if kind=='inheritance' else 'endArrow=open;endFill=0;'
    if kind=='dependency':style+='dashed=1;jumpStyle=arc;jumpSize=16;'
    if kind=='aggregation':style+='startArrow=diamond;startFill=0;'
    ax,ay,aw,ah=nodes[a]; bx,by,bw,bh=nodes[b]
    sx,sy=points[0]; tx,ty=points[-1]
    style+=f'exitX={(sx-ax)/aw};exitY={(sy-ay)/ah};entryX={(tx-bx)/bw};entryY={(ty-by)/bh};exitPerimeter=0;entryPerimeter=0;'
    cell=ET.SubElement(root,'mxCell',id='edge'+str(len(root)),value=label,edge='1',parent='1',source=a,target=b,style='html=1;strokeWidth=2;strokeColor=#000000;fontSize=21;'+style)
    g=ET.SubElement(cell,'mxGeometry',relative='1',attrib={'as':'geometry'})
    ET.SubElement(g,'mxPoint',x=str(points[0][0]),y=str(points[0][1]),attrib={'as':'sourcePoint'})
    ET.SubElement(g,'mxPoint',x=str(points[-1][0]),y=str(points[-1][1]),attrib={'as':'targetPoint'})
    arr=ET.SubElement(g,'Array',attrib={'as':'points'})
    for px,py in points[1:-1]: ET.SubElement(arr,'mxPoint',x=str(px),y=str(py))

text(65,65,'Диаграмма классов программного обеспечения',43,bold=True)
text(65,108,'Интерактивный конструктор планетных систем',25,color='#000000')
for x,w,title,c in [(45,640,'УПРАВЛЕНИЕ','#ffffff'),(725,965,'ОБЪЕКТЫ СЦЕНЫ','#ffffff'),(1730,625,'ВИЗУАЛИЗАЦИЯ','#ffffff')]:
    parts.append(f'<rect x="{x}" y="142" width="{w}" height="1060" fill="{c}"/>')
    text(x+22,180,title,23,bold=True,color='#000000')
box('ui',70,220,275,'MainWindow',['+ saveProject(path)','+ loadProject(path)'])
box('facade',70,435,275,'Facade',['+ execute(command)'])
box('cmd',385,435,275,'BaseCommand',['+ execute()'],True)
box('add',385,650,275,'AddPlanetCommand',['+ execute()'])
box('sm',70,860,590,'SceneManager',['+ addPlanet(...)','+ advanceOrbits(dt)','+ accept(visitor)'])
box('scene',70,1080,330,'Scene',['+ addObject(obj)'])
box('obj',1000,220,300,'BaseObject',['+ accept(visitor)','+ clone()'],True,'#ffffff')
box('comp',760,435,300,'Composite',['+ add(obj)','+ remove(id)'],False,'#ffffff')
box('prim',1310,435,340,'Primitive',['+ isComposite()'],True,'#ffffff')
box('vis',1310,650,340,'VisibleObject',['+ isVisible()'],True,'#ffffff')
box('model',1310,850,340,'BaseModel',['# m_impl: SphereImpl'],True,'#ffffff')
box('body',1310,1080,340,'CelestialBody',['+ accept(visitor)'],False,'#ffffff')
box('impl',760,850,440,'SphereImpl',['+ generateMesh()','+ advance(dt, focus)'],True,'#ffffff')
box('uv',760,1080,440,'ParametricSphereImpl',['+ generateMesh()'],False,'#ffffff')
box('dm',1760,220,560,'DrawManager',['+ draw()'],False,'#ffffff')
box('bv',2020,435,300,'BaseVisitor',['+ visit(sphere)'],True,'#ffffff')
box('dv',1760,650,450,'DrawVisitor',['+ visit(sphere)'],False,'#ffffff')
box('rs',1760,850,560,'BaseRenderStrategy',['+ renderSphere(...)','+ flushScene(painter)'],True,'#ffffff')
box('dr',1760,1080,560,'DefaultRenderStrategy',['+ renderSphere(...)'],False,'#ffffff')
edge('ui','facade',[(207,360),(207,435)],'association')
edge('facade','cmd',[(345,490),(385,490)])
edge('add','cmd',[(522,650),(522,544)],'inheritance')
edge('add','sm',[(522,759),(522,860)],label='использует',labelpos=(530,812))
edge('sm','scene',[(235,1031),(235,1080)],'association')
edge('scene','obj',[(400,1134),(705,1134),(705,203),(970,203),(970,270),(1000,270)],'aggregation','0..*', (420,1120))
edge('comp','obj',[(910,435),(910,397),(1080,397),(1080,360)],'inheritance')
edge('prim','obj',[(1480,435),(1480,397),(1230,397),(1230,360)],'inheritance')
edge('comp','obj',[(760,490),(740,490),(740,207),(1150,207),(1150,220)],'aggregation','0..*', (760,235))
edge('vis','prim',[(1480,650),(1480,544)],'inheritance')
edge('model','vis',[(1480,850),(1480,759)],'inheritance')
edge('body','model',[(1480,1080),(1480,959)],'inheritance')
edge('model','impl',[(1310,910),(1200,910)],'aggregation','1', (1245,896))
edge('uv','impl',[(980,1080),(980,990)],'inheritance')
edge('dm','dv',[(1760,280),(1710,280),(1710,705),(1760,705)],label='создаёт¹',labelpos=(1740,610))
edge('dv','bv',[(2110,650),(2110,544)],'inheritance')
edge('dv','rs',[(1985,759),(1985,850)],'association')
edge('dr','rs',[(2040,1080),(2040,990)],'inheritance')
edge('dv','impl',[(1820,759),(1820,805),(1100,805),(1100,850)],label='visit()',labelpos=(1120,790))
text(65,1247,'△  наследование     ◇→  агрегация     →  ассоциация     пунктир — зависимость     курсив: абстрактный класс',24)
text(65,1291,'Показаны ключевые методы; камеры, свет, остальные команды и стратегии опущены.  ¹ Через DrawVisitorCreator.',23,color='#000000')
for index,(x,y,w,h,label,size) in enumerate([
    (65,20,2250,65,'Диаграмма классов программного обеспечения',43),
    (65,82,2250,40,'Интерактивный конструктор планетных систем',25),
    (65,150,600,40,'УПРАВЛЕНИЕ',23),(747,150,900,40,'ОБЪЕКТЫ СЦЕНЫ',23),(1752,150,600,40,'ВИЗУАЛИЗАЦИЯ',23),
    (65,1215,2270,40,'△ наследование; ◇→ агрегация; → ассоциация; пунктир — зависимость; курсив — абстрактный класс',24),
    (65,1260,2270,40,'Показаны ключевые методы; камеры, свет, остальные команды и стратегии опущены. ¹ Через DrawVisitorCreator.',23)
]):
    cell=ET.SubElement(root,'mxCell',id='label'+str(index),value=label,vertex='1',parent='1',style=f'text;html=1;align=left;verticalAlign=middle;fontFamily=Times New Roman;fontSize={size};fontColor=#000000;')
    ET.SubElement(cell,'mxGeometry',x=str(x),y=str(y),width=str(w),height=str(h),attrib={'as':'geometry'})
parts.append('</svg>')
(OUT/'class-diagram.svg').write_text('\n'.join(parts))
ET.indent(mx)
ET.ElementTree(mx).write(OUT/'class-diagram.drawio',encoding='utf-8',xml_declaration=True)
