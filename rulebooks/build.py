import json,os,re,sys,glob
root=os.path.dirname(os.path.abspath(__file__))
books={}
for path in sorted(glob.glob(root+'/*.json')):
    if os.path.basename(path) in('places.json','balconies.json'): continue
    book=json.load(open(path))
    if book.get('confidence')!='none' and (book.get('gaps') or book.get('limits')): books[book['id']]=book
places=json.load(open(root+'/places.json'))
balconies=json.load(open(root+'/balconies.json'))

def num(value): return f'{value:.4f}'.rstrip('0').rstrip('.') or '0'
def text(value): return '"'+value.replace('\\','\\\\').replace('"','\\"')+'"'
def bounds(when,key):
    if key not in when: return '{}'
    low,high=when[key]
    if high is None: return '{'+num(low)+'}' if low else '{}'
    return f'{{{num(low or 0)},{num(high)}}}'
def forms(when):
    bits={'detached':1,'semi':2,'row':4}
    return sum(bits[f] for f in when['form']) if 'form' in when else 7
def gap(value):
    if not isinstance(value,dict): return '{'+num(value or 0)+'}' if value else '{}'
    if set(value)<={'centre','min'}: return f"{{{num(value.get('min',0))},{num(value['centre'])},FromRoadCentre}}"
    if set(value)<={'pct','of','min'}:
        return f"{{{num(value.get('min',0))},{num(value['pct']/100)},{ {'depth':'ShareOfDepth','width':'ShareOfWidth','height':'ShareOfHeight','road':'ShareOfRoad'}[value['of']]}}}"
    raise SystemExit(f'unknown gap {value}')
def height(value):
    if not isinstance(value,dict): return [value or 0,0,0,0]
    if not set(value)<={'road_times','plus_front','min','max'}: raise SystemExit(f'unknown height {value}')
    return [value.get('max',0),value['road_times'],value.get('plus_front',0),value.get('min',0)]

allowed={'gaps':{'area','road','height','width','depth','form'},'limits':{'area','road','height','width','depth','form'},'parking':{'area','road','width','built','carpet'}}
tables={'gaps':[],'limits':[],'parking':[],'balconies':[]}
def store(kind,rows):
    rows=list(rows)
    if not rows: return 0,0
    table=tables[kind]
    for start in range(len(table)-len(rows)+1):
        if table[start:start+len(rows)]==rows: return start,len(rows)
    table.extend(rows)
    return len(table)-len(rows),len(rows)
def merged(rows):
    result=[]
    for row in rows:
        if not result or result[-1]!=row: result.append(row)
    return result

order,summaries=[],[]
for name,book in books.items():
    for kind in allowed:
        for row in book.get(kind) or []:
            if not set(row['when'])<=allowed[kind]: raise SystemExit(f'{name}: unknown condition {row["when"]}')
    def gap_row(row):
        w=row['when']
        return '{'+','.join(bounds(w,k) for k in('area','road','height','width','depth'))+f",{forms(w)},{gap(row['front'])},{gap(row['rear'])},{{{gap(row['side1'])},{gap(row['side2'])}}}}}"
    def limit_row(row):
        w=row['when'];basic=.01 if row.get('far')==0 else row.get('far') or 0
        most=max(row.get('far_max') or 0,basic)
        return '{'+','.join(bounds(w,k) for k in('area','road','height','width','depth'))+f",{forms(w)},"+','.join(num(v) for v in [basic or most,most,row.get('cover') or 0,row.get('cover_to') or 0]+height(row.get('height')))+'}'
    def parking_row(row):
        unknown=[k for k in row if 'per_' in k and k not in('cars_per_100_sqm','cars_per_far_sqm')]
        if unknown: raise SystemExit(f'{name}: unknown parking {unknown}')
        w=row['when'];cars=row.get('cars') or 0;per=str(row.get('per') or '')
        floor=cars if per=='floor' else 0
        hundred=row.get('cars_per_100_sqm') or (100/row['cars_per_far_sqm'] if row.get('cars_per_far_sqm') else cars*100/float(re.match(r'(\d+) sqm',per)[1]) if re.match(r'\d+ sqm',per) else 0)
        if per not in('','dwelling unit') and not floor and not hundred: raise SystemExit(f'{name}: unknown parking {row}')
        fixed=0 if floor or hundred else cars
        return '{'+','.join(bounds(w,k) for k in('area','road','width','built','carpet'))+f',{num(fixed)},{num(floor)},{num(hundred)}}}'
    def balcony_row(row):
        side={None:7,'front':1,'rear':2,'side':4}[row.get('side')];floor={None:3,'first':1,'upper':2}[row.get('floor')]
        return f"{{{bounds(row,'gap')},{bounds(row,'land')},{side},{floor},{num(row.get('max') or 0)},{num(row.get('share') or 0)},{num(row.get('clear') or 0)}}}"
    parts=[]
    for kind,convert in(('gaps',gap_row),('limits',limit_row),('parking',parking_row)):
        parts+=store(kind,merged(convert(r) for r in book.get(kind) or []))
    m=book.get('minimums') or {};c=book.get('counts') or {}
    projection=balconies.get(name) or {'rows':[{'gap':[m.get('balcony_from') or 0,None],'max':m['balcony_max'],'clear':m.get('balcony_clear')}] if m.get('balcony_max') else []}
    parts+=store('balconies',[balcony_row(r) for r in projection['rows']])
    sizes=','.join(num(m.get(k) or 0) for k in('stair_width','tread','riser','bath_area','bath_width','wc_area','wc_width'))
    share=c.get('balcony_in_far');share=1 if share is None or share is True else 0 if share is False else share
    flag=lambda k:'false' if c.get(k) is False else 'true'
    order.append(name)
    summaries.append(f"    {{{text(book['short'])},{','.join(map(str,parts))},{{{sizes}}},{num(projection.get('length') or 0)},{num(share)},{flag('stilt_parking_in_far')},{flag('stilt_in_height')},{'true' if book.get('slabs') else 'false'}}}")

used,lines=set(),[]
for place in sorted(places,key=lambda p:p['name'].lower()):
    line=f"{{{place['code']},{text(place['name'])},{text(place.get('state',''))},{text(', '.join(place.get('aliases',[])))}"
    if place.get('note'): line+=','+text(place['note'])
    line+='}'
    if 'authority' in place: line+=f",{place['authority']},{num(place['cap'])},{num(place['parking'])}"
    elif place.get('book') in books:
        used|={place['book'],place.get('old')}
        line+=f",Handbook,0,0,{order.index(place['book'])}"
        if place.get('old'): line+=f",{order.index(place['old'])}"
    else:
        line+=',NoRules'
        if place.get('book'): print('missing book',place['book'],file=sys.stderr)
    lines.append('    {'+line+'}')
codes=[p['code'] for p in places]
if len(codes)!=len(set(codes)): raise SystemExit('duplicate place code')
for name in set(books)-used: print('unused book',name,file=sys.stderr)
out=''
for kind,(type_,name) in {'gaps':('GapRow','gapRows'),'limits':('LimitRow','limitRows'),'parking':('ParkingRow','parkingRows'),'balconies':('BalconyRow','balconyRows')}.items():
    out+=f'static const {type_} {name}[]={{\n    '+',\n    '.join(tables[kind])+'\n};\n\n'
out+='static const Rulebook rulebooks[]={\n'+',\n'.join(summaries)+'\n};\n\nstatic const PlaceEntry entries[]={\n'+',\n'.join(lines)+'\n};\n'
open(root+'/../rulebooks.inc','w').write(out)
print(len(books),'rulebooks,',{k:len(v) for k,v in tables.items()},len(places),'places',len(out)//1024,'KB')

def cell(value): return ' '.join(str(value or '').split()).replace('|','/')
page=['# Rulebook sources','','Each number in `rulebooks.inc` comes from the documents below. The JSON file for each rulebook keeps the quoted text and page for every row. Run `python3 rulebooks/build.py` after you change one.','']
page+=['| Place | Rulebook | Date | Reading |','| --- | --- | --- | --- |']
for place in sorted(places,key=lambda p:p['name'].lower()):
    for key in('book','old'):
        book=books.get(place.get(key))
        if book: page.append(f"| {place['name']}{', old town' if key=='old' else ''} | [{cell(book['title'])}]({cell(book['url']).split(' ')[0]}) | {cell(book['date'])} | {book['confidence']} |")
page+=['','## What the app does not cover','']
for name in order:
    book=books[name]
    if book.get('not_encoded'): page+=[f"### {cell(book['short'])}",'']+['- '+cell(line) for line in book['not_encoded']]+['']
open(root+'/SOURCES.md','w').write('\n'.join(page).rstrip()+'\n')
