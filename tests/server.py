# server.py <home-tabs-host> <stock shellui.elf> <app.db>: runs the app against stand-in console folders. GPL-3.0-or-later
import sys,os,json,time,shutil,subprocess,tempfile,threading,http.client,socket
EXE,STOCK,DB=map(os.path.abspath,sys.argv[1:4]); stock=open(STOCK,'rb').read(); LAY=os.path.join(os.path.dirname(os.path.abspath(__file__)),'layouts'); lay=lambda n:open(f'{LAY}/{n}.json').read()
class Con:
    def __init__(s,port,live=True,cfg=None):
        s.port=port; s.r=tempfile.mkdtemp(); A=s.r+'/user/data/nexHEN/'
        for d in ['user/data/nexHEN/assets','user/data/nexHEN/logs','data/home-tabs','system_data/priv/mms','mnt/sandbox/NPXS40002_000','user/bgft','user/app/PPSA99318/sce_sys']: os.makedirs(f'{s.r}/{d}')
        s.live=A+'assets/shellui.elf'; s.dlog=A+'logs/daemon.txt'; s.slog=A+'logs/shellui.txt'; shutil.copy(DB,s.r+'/system_data/priv/mms/app.db'); s.pid(100); open(s.slog,'w').write('old [tabs] ready, 3 tabs, react true\n')
        open(s.r+'/user/app/PPSA99318/sce_sys/icon0.png','wb').write(b'\x89PNG\r\n\x1a\n'+b'x'*20)
        if live: s.nexhen()
        if cfg: open(s.r+'/data/home-tabs/config.json','w').write(cfg)
    def pid(s,n=None):
        if n is None: return int(open(s.r+'/shell.pid').read())
        open(s.r+'/shell.pid.x','w').write(str(n)); os.replace(s.r+'/shell.pid.x',s.r+'/shell.pid')
    def nexhen(s,b=stock): open(s.live,'wb').write(b)
    def inject(s,ours): open(s.dlog,'a').write(f'[INFO] [ShellUI] Injected into SceShellUI pid {s.pid()}\n'); ours and open(s.slog,'a').write('[tabs] ready, 3 tabs, react true\n')
    def go(s): s.p=subprocess.Popen([EXE],env={**os.environ,'HT_ROOT':s.r,'HT_PORT':str(s.port)},stdout=open(s.r+'/out','w'),stderr=subprocess.STDOUT); time.sleep(1.2); return s
    def q(s,u,body=None,h=None):
        c=http.client.HTTPConnection('127.0.0.1',s.port,timeout=10); H={'X-Home-Tabs':'1'} if h is None else h; c.request('GET' if body is None else 'POST',u,body,H); r=c.getresponse(); b=r.read(); return r.status,(json.loads(b) if 'json' in r.getheader('Content-Type') else b)
    def st(s): return s.q('/api/state')[1]
    def ours(s): return b'g.__homeTabs' in open(s.live,'rb').read()
    def end(s):
        assert s.p.poll() is None,open(s.r+'/out').read(); s.p.terminate(); s.p.wait(); o=open(s.r+'/out').read(); assert 'ERROR' not in o and 'runtime error' not in o,o; shutil.rmtree(s.r)
def page():
    c=Con(9101).go(); a=c.st(); assert a['works'] and not a['on'] and not c.ours(),a
    s,b=c.q('/'); assert s==200 and b'<title>Home Tabs' in b
    s,l=c.q('/api/apps'); assert s==200 and len(l)>80 and any(x['id']=='PPSA98260' and x['media'] for x in l); assert c.q('/icon/PPSA99318')[0]==200 and c.q('/icon/../../x')[0]==404 and c.q('/icon/PPSA00000')[0]==404
    s,a=c.q('/api/save',lay('three')); assert s==200 and a['on'] and a['restarting'],a; assert c.ours() and os.path.getsize(c.live)==len(stock)
    time.sleep(4.5); a=c.st(); assert c.pid()==102 and not a['restarting'] and not a['stale'],a
    assert open(c.r+'/data/home-tabs/stock.elf','rb').read()==stock
    for bad in ['','[]','{"tabs":1','{"tabs":"game media"} x',lay('three').replace('Play','Mi\u0001'),lay('three').replace('Play','*/ alert(1)'),lay('three')[:-1]+',"x":'+'['*50+']'*50+'}']:
        s,a=c.q('/api/save',bad.encode()); assert s==400,(bad[:40],s,a)
    s,a=c.q('/api/save',lay('huge')); assert s==200 and c.ours() and b'"apps":{},' in open(c.live,'rb').read() and len(c.q('/live')[1]['apps']['game'])>8000,a; s,a=c.q('/api/save',lay('two').replace('"A"','"'+'A'*9000+'"')); assert s==409 and 'too long' in a['error'],a; assert len(c.q('/live')[1]['apps'])==1; c.q('/api/save',lay('three')); time.sleep(4.5); c.pid(102)
    assert c.q('/api/save',lay('two'),{})[0]==403 and c.q('/api/state',None,{'Host':'evil.example'})[0]==403 and c.q('/api/state',None,{'Host':'localhost.evil.example'})[0]==403 and c.q('/api/state',None,{'Host':'192.168.0.20:8097'})[0]==200
    for raw in [b'GET',b'\r\n\r\n',b'POST /api/save HTTP/1.1\r\nHost: 1.1.1.1\r\nX-Home-Tabs: 1\r\nContent-Length: 999999999\r\n\r\n',b'\x00'*3000]:
        k=socket.create_connection(('127.0.0.1',c.port)); k.sendall(raw); k.shutdown(1); k.recv(200); k.close()
    s,a=c.q('/api/off',''); assert not a['on'] and open(c.live,'rb').read()==stock; time.sleep(4.5); assert c.pid()==104
    c.q('/api/save',lay('five')); assert c.ours()
    o=c.p; c.go(); assert o.wait(3)==0 and c.ours(); c.end()
def boot():   # app first, nexHEN second: the usual start. No home screen restart
    c=Con(9102,cfg=lay('three')); shutil.copy(STOCK,c.r+'/data/home-tabs/stock.elf'); c.go(); assert c.ours(); time.sleep(1.1); open(c.live,'wb').write(stock[:500000]); time.sleep(.1); assert not c.ours(); c.nexhen(); time.sleep(.3); assert c.ours(); c.inject(True); time.sleep(10); assert c.pid()==100 and not c.st()['stale']; c.end()
def late():   # nexHEN loaded its own script already: one restart
    c=Con(9103,cfg=lay('three')); c.inject(False); c.go(); assert c.ours(); time.sleep(9.5); assert c.pid()==102,c.pid(); c.inject(True); time.sleep(9); assert c.pid()==102; c.end()
def crash():  # the home screen ends by itself after our restart: tabs go off, original back
    c=Con(9104,cfg=lay('two')).go(); c.q('/api/save',lay('three')); time.sleep(5); assert c.pid()==102; c.pid(110); time.sleep(1.6); a=c.st(); assert not a['on'] and open(c.live,'rb').read()==stock and 'turned off' in a['note'],a; c.end()
def game():   # an open game holds the restart back
    c=Con(9105); g=c.r+'/mnt/sandbox/PPSA01547_000'; os.mkdir(g); c.go(); c.q('/api/save',lay('three')); time.sleep(5.5); a=c.st(); assert c.pid()==100 and a['restarting'] and a['open']=='PPSA01547',a; os.rmdir(g); time.sleep(1.6); assert c.pid()==102; c.end()
def update(): # other nexHEN versions: a harmless change is taken over, an unknown one is left alone
    c=Con(9106,cfg=lay('three')).go(); n=stock+b'\0'*64; c.nexhen(n); time.sleep(.8); assert c.ours() and open(c.r+'/data/home-tabs/stock.elf','rb').read()==n
    n=stock.replace(b'remember(list, space);',b'remembar(list, space);'); c.nexhen(n); time.sleep(.8); a=c.st(); assert open(c.live,'rb').read()==n and not a['works'],a; assert c.q('/api/save',lay('two'))[0]==200 and open(c.live,'rb').read()==n; c.end()
def live():   # a home screen that asks for the layout gets changes without a restart; a missing system folder comes back
    c=Con(9108,cfg=lay('three')); c.go(); c.inject(True); assert c.q('/live')[1]['tabs'][0]['name']=='Play'; s,a=c.q('/api/save',lay('five')); assert a['live'] and not a['restarting'] and c.ours(),a; assert len(c.q('/live')[1]['tabs'])==5; time.sleep(4); assert c.pid()==100
    os.rmdir(c.r+'/user/bgft'); time.sleep(1.5); assert os.path.isdir(c.r+'/user/bgft'); c.q('/api/off',''); assert c.q('/live')[0]==404; c.end()
def none():   # nexHEN never loaded
    c=Con(9107,live=False).go(); a=c.st(); assert not a['works'] and 'nexHEN' in a['note'],a; assert c.q('/api/save',lay('two'))[0]==409; c.nexhen(); time.sleep(.8); assert c.st()['works']; c.end()
def trial():  # a tried layout is shown, never saved, and goes away by itself or when the home screen ends
    c=Con(9109,cfg=lay('three')); c.go(); c.inject(True); f=c.r+'/data/home-tabs/config.json'; was=open(f).read(); el=open(c.live,'rb').read(); n=lambda: len(c.q('/live')[1]['tabs'])
    assert c.q('/api/try',lay('five'))[0]==409; assert n()==3; assert c.q('/api/try','{')[0]==400
    s,a=c.q('/api/try',lay('five')); assert s==200 and a['trying']>0 and not a['tryfailed'],a; assert n()==5 and open(f).read()==was and open(c.live,'rb').read()==el
    time.sleep(4.2); assert n()==3 and c.st()['trying']==0 and c.pid()==100
    c.q('/api/try',lay('five')); assert n()==5; assert c.q('/api/try','')[0]==200 and n()==3
    c.q('/api/try',lay('five')); c.pid(120); time.sleep(1.6); a=c.st(); assert a['tryfailed'] and a['on'] and n()==3 and open(f).read()==was,a
    c.q('/api/try',lay('five')); c.q('/api/save',lay('two')); assert n()==len(json.loads(lay('two'))['tabs']) and not c.st()['tryfailed']; c.end()
def refused(): # the home screen says it cannot draw our text style: the page is told, and a trial ends at once
    c=Con(9110,cfg=lay('three')); c.go(); c.inject(True); assert c.q('/live/bad')[0]==200 and c.st()['refused']; c.q('/live'); assert not c.st()['refused']
    c.q('/api/try',lay('five')); assert len(c.q('/live/bad')[1]['tabs'])==5 and not c.st()['tryfailed']; assert len(c.q('/live/bad')[1]['tabs'])==3; a=c.st(); assert a['tryfailed'] and not a['trying'] and c.pid()==100,a; c.end()
def pics():   # names as pictures: stored, handed to the home screen, checked, and old ones cleared
    c=Con(9111,cfg=lay('three')); c.go(); c.inject(True); import struct
    png=lambda w,h,n=300: b'\x89PNG\r\n\x1a\n\0\0\0\rIHDR'+struct.pack('>II',w,h)+b'x'*n; d=c.r+'/data/home-tabs/pic'; code=lambda u,b: c.q(u,b)[0]
    def got(u):
        k=socket.create_connection(('127.0.0.1',c.port)); k.sendall(b'GET '+u.encode()+b' HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n'); r=b''
        while 1:
            x=k.recv(65536)
            if not x: return r
            r+=x
    for v in (5,6): assert code('/api/pic/%d-game-1'%v,png(800,150,200000))==200 and got('/pic/%d-game-1'%v).endswith(png(800,150,200000)) and c.st()['pics']==v-4
    assert b' 404 ' in got('/pic/5-game-1')[:20]
    for u,b in [('/api/pic/5-game-2',png(9,9)),('/api/pic/../../x',png(9,9)),('/api/pic/5-..-1',png(9,9)),('/api/pic/5-game-1',b'GIF89a'*20),('/api/pic/5-game-1',png(9000,9)),('/api/pic/5-game-1',png(9,0))]: assert code(u,b)==400,u
    assert b' 404 ' in got('/pic/../config.json')[:20] and b'wOF2' in got('/font/fredoka') and b' 404 ' in got('/font/x')[:20]
    y=json.loads(lay('three')); y['style']={**y.get('style',{}),'pic':{'v':6,'game':[400,75,9]}}; assert code('/api/save',json.dumps(y,separators=(',',':')))==200; assert os.listdir(d)==['6-game-1'] and c.st()['pics']==0; c.end()
bad=[]
def run(f):
    try: f(); print('PASS',f.__name__,flush=True)
    except BaseException as e: import traceback; bad.append(1); print('FAIL',f.__name__,traceback.format_exc(),flush=True)
T=[threading.Thread(target=run,args=(f,)) for f in (page,boot,late,crash,game,update,none,live,trial,refused,pics)]; [t.start() for t in T]; [t.join() for t in T]; sys.exit(bool(bad))
