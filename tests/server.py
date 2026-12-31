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
def until(f,s=6):
    e=time.time()+s
    while not f() and time.time()<e: time.sleep(.2)
    return f()
def page():
    c=Con(9101).go(); a=c.st(); assert a['works'] and not a['on'] and not c.ours(),a
    s,b=c.q('/'); assert s==200 and b'<title>Home Tabs' in b and b.rstrip().endswith(b'</html>'); assert c.q('/?again')[1]==b
    log=c.r+'/data/home-tabs/log.txt'; assert c.q('/api/why','x',{})[0]==403 and c.q('/api/why','no\nway %s '+'y'*900)[0]==200; t=open(log).read(); assert 'could not start: no way %s y' in t and 'y'*400 not in t; [c.q('/api/why','again') for _ in range(30)]; assert open(log).read().count('could not start')==20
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
    s,a=c.q('/api/off',''); assert not a['on'] and open(c.live,'rb').read()==stock; assert until(lambda: c.pid()==104,9)
    c.q('/api/save',lay('five')); assert c.ours()
    o=c.p; c.go(); assert o.wait(3)==0 and c.ours(); c.end()
def boot():   # app first, nexHEN second: the usual start. No home screen restart
    c=Con(9102,cfg=lay('three')); shutil.copy(STOCK,c.r+'/data/home-tabs/stock.elf'); c.go(); assert c.ours(); time.sleep(1.1); open(c.live,'wb').write(stock[:500000]); time.sleep(.1); assert not c.ours(); c.nexhen(); time.sleep(.3); assert c.ours(); c.inject(True); time.sleep(10); assert c.pid()==100 and not c.st()['stale']; c.end()
def late():   # nexHEN loaded its own script already: one restart
    c=Con(9103,cfg=lay('three')); c.inject(False); c.go(); assert c.ours(); time.sleep(9.5); assert c.pid()==102,c.pid(); c.inject(True); time.sleep(9); assert c.pid()==102; c.end()
def crash():  # the home screen ends by itself after our restart: tabs go off, original back
    c=Con(9104,cfg=lay('two')).go(); c.q('/api/save',lay('three')); time.sleep(5); assert c.pid()==102; c.pid(110); time.sleep(1.6); a=c.st(); assert not a['on'] and open(c.live,'rb').read()==stock and 'turned off' in a['note'],a; c.end()
def calm():   # the home screen crashes by itself while names move: the movement goes, the tabs stay; without a report of a crash nothing changes
    y=json.loads(lay('three')); y['style']={**y.get('style',{}),'pic':{'v':6,'game':[400,75,9,140],'fx':1}}; t=json.dumps(y,separators=(',',':')); c=Con(9116,cfg=t).go(); c.inject(True); c.q('/live'); f=c.r+'/data/home-tabs/config.json'; h=c.r+'/system_data/priv/error/history'; os.makedirs(h)
    open(h+'/00000001.json','w').write('{"titleId":"NPXS40087"}'); os.utime(h+'/00000001.json',(1,1)); open(h+'/00000002.json','w').write('{"shortError":"CE-108262-9","titleId":"PPSA01547"}'); open(h+'/00000004.json','w').write('{"shortError":"CE-105773-3","titleId":"NPXS40087"}')
    c.q('/pic/6-fx-0'); c.pid(120); time.sleep(1.6); a=c.st(); assert a['on'] and not a['calmed'] and open(f).read()==t,a
    open(h+'/00000003.json','w').write('{"shortError":"CE-108262-9","titleId":"NPXS40087"}'); c.pid(122); time.sleep(1.6); a=c.st(); assert not a['calmed'] and open(f).read()==t,'it never played, so it is not to blame'
    c.q('/pic/6-fx-0'); c.pid(121); time.sleep(1.6); a=c.st(); assert a['on'] and a['calmed'] and '"fx"' not in open(f).read() and json.loads(open(f).read())['style']['pic']['game']==[400,75,9,140] and c.ours(),a
    assert c.q('/api/save',t)[0]==200 and not c.st()['calmed']; c.end()
def game():   # an open game holds the restart back
    c=Con(9105); g=c.r+'/mnt/sandbox/PPSA01547_000'; os.mkdir(g); c.go(); c.q('/api/save',lay('three')); time.sleep(5.5); a=c.st(); assert c.pid()==100 and a['restarting'] and a['open']=='PPSA01547',a; os.rmdir(g); time.sleep(1.6); assert c.pid()==102; c.end()
def paused(): # names rest while a game is on the screen, not while it is paused; a restart waits for both
    c=Con(9118,cfg=lay('three')).go(); c.inject(True); h=lambda: c.q('/live') and (time.sleep(2.2),opened(c))[1]; g=c.r+'/mnt/sandbox/PPSA01547_000'
    def front(t): open(c.r+'/front.x','w').write(t); os.replace(c.r+'/front.x',c.r+'/front')
    assert not h(); os.mkdir(g); front('600a 600a'); assert h(); front('4007 600a'); assert not h(); front('600a 600a'); assert h()
    front('700b 0'); assert h(); front('4007 0'); assert not h(); front('0 0'); assert h() # an app the console does not count as a game; no answer
    front('700b 0 4007'); assert h(); front('4007 0 4007'); assert not h()
    c.pid(150); time.sleep(1.5); c.inject(True); front('4066 0 4066'); assert not h(); front('700b 0 4066'); assert h() # the home screen restarted while an app stayed loaded
    c.pid(151); time.sleep(1.5); c.inject(True); front('4077 700b 0'); assert not h(); front('700b 700b 0'); assert h(); c.pid(100); time.sleep(1.5); c.inject(True)
    front('4007 600a'); c.q('/api/restart',''); time.sleep(5); a=c.st(); assert c.pid()==100 and a['restarting'] and a['open']=='PPSA01547',a
    os.rmdir(g); time.sleep(2.5); assert c.pid()!=100; c.end()
def hub():    # the page under an app gets the saved or tried layout and the media apps, and nothing while tabs are off
    c=Con(9119,cfg=lay('three')).go(); s,a=c.q('/hub'); assert s==200 and a['c']==json.loads(lay('three')) and 'PPSA98260' in a['m'] and 'PPSA99318' not in a['m'],a
    assert not c.st()['live']; c.q('/api/off',''); assert c.q('/hub')[0]==404; c.end()
def opened(c):
    k=http.client.HTTPConnection('127.0.0.1',c.port,timeout=10); k.request('GET','/live',None,{'X-Home-Tabs':'1'}); r=k.getresponse(); r.read(); return r.getheader('X-Open')=='1'
def update(): # other nexHEN versions: a harmless change is taken over, an unknown one is left alone
    c=Con(9106,cfg=lay('three')).go(); n=stock+b'\0'*64; c.nexhen(n); time.sleep(.8); assert c.ours() and open(c.r+'/data/home-tabs/stock.elf','rb').read()==n
    n=stock.replace(b'remember(list, space);',b'remembar(list, space);'); c.nexhen(n); time.sleep(.8); a=c.st(); assert open(c.live,'rb').read()==n and not a['works'],a; assert c.q('/api/save',lay('two'))[0]==200 and open(c.live,'rb').read()==n; c.end()
def live():   # a home screen that asks for the layout gets changes without a restart; a missing system folder comes back
    c=Con(9108,cfg=lay('three')); c.go(); c.inject(True); assert c.q('/live')[1]['tabs'][0]['name']=='Play'; s,a=c.q('/api/save',lay('five')); assert a['live'] and not a['restarting'] and c.ours(),a; assert len(c.q('/live')[1]['tabs'])==5; time.sleep(4); assert c.pid()==100
    y=json.loads(lay('three')); y['style']={'gap':9,'look':{'f':'bungee','z':40}}; y['first']='PPSA01547'; t=json.dumps(y,separators=(',',':')); assert c.q('/api/save',t)[0]==200  # the home screen does not get the page's own settings, the saved layout keeps them
    z=c.q('/live')[1]; assert z['style']=={'gap':9,'look':{}} and z['first']=='PPSA01547',z; assert open(c.r+'/data/home-tabs/config.json').read()==t and b'bungee' not in open(c.live,'rb').read()[-200000:]
    os.rmdir(c.r+'/user/bgft'); time.sleep(1.5); assert os.path.isdir(c.r+'/user/bgft'); c.q('/api/off',''); assert c.q('/live')[0]==404; c.end()
def none():   # nexHEN never loaded
    c=Con(9107,live=False).go(); a=c.st(); assert not a['works'] and 'nexHEN' in a['note'],a; assert c.q('/api/save',lay('two'))[0]==409; c.nexhen(); assert until(lambda: c.st()['works']); c.end()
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
    assert b' 404 ' in got('/pic/5-game-1')[:20]; j=b'{"game":[{"p":"fx-1"}]}'; assert code('/api/pic/6-fx-0',j)==200 and got('/pic/6-fx-0').endswith(j) and b'application/json' in got('/pic/6-fx-0') and code('/api/pic/6-game-99',png(9,9))==200
    for f in ('6-fx-0','6-game-99'): os.unlink(d+'/'+f)
    for u,b in [('/api/pic/5-game-100',png(9,9)),('/api/pic/5-game-07',png(9,9)),('/api/pic/5-game-0',b'{}'),('/api/pic/5-fx-1',b'{"a":1}'),('/api/pic/5-fx-0',b'[1]'),('/api/pic/../../x',png(9,9)),('/api/pic/5-..-1',png(9,9)),('/api/pic/5-game-1',b'GIF89a'*20),('/api/pic/5-game-1',png(9000,9)),('/api/pic/5-game-1',png(9,0))]: assert code(u,b)==400,u
    assert b' 404 ' in got('/pic/../config.json')[:20] and b'wOF2' in got('/font/fredoka') and b' 404 ' in got('/font/x')[:20]
    y=json.loads(lay('three')); y['style']={**y.get('style',{}),'pic':{'v':6,'game':[400,75,9]}}; assert code('/api/save',json.dumps(y,separators=(',',':')))==200; assert os.listdir(d)==['6-game-1'] and c.st()['pics']==0; c.end()
def own():    # the owner's icons and fonts: checked, stored, listed, removed
    c=Con(9112,cfg=lay('three')).go(); import struct
    png=lambda w,h,n=900000: b'\x89PNG\r\n\x1a\n\0\0\0\rIHDR'+struct.pack('>II',w,h)+b'i'*n; D=c.r+'/data/home-tabs/'
    p=png(512,512); assert c.q('/api/icon/PPSA99318',p)[0]==200 and open(D+'icons/PPSA99318.png','rb').read()==p and c.q('/icon/PPSA99318?v=3')[1]==p and len(c.q('/plain/PPSA99318')[1])==28
    for u,b in [('/api/icon/PPSA99318',png(512,511)),('/api/icon/PPSA99318',png(512+65536,512)),('/api/icon/PPSA99318',b'GIF89a'*50),('/api/icon/../../x',p),('/api/icon/ppsa99318',p),('/api/icon/PPSA99318',png(512,512,3<<20))]: assert c.q(u,b)[0]==400,u
    assert open(D+'icons/PPSA99318.png','rb').read()==p and c.q('/api/icon/PPSA99318',p,{})[0]==403
    F=b'OTTO'+bytes(range(256))*20000; assert c.q('/api/fonts')[1]==[] and c.q('/api/font/my-Cool-Font',F)[1]==['my-Cool-Font'] and c.q('/font/my-Cool-Font')[1]==F
    for u,b in [('/api/font/Cool',F),('/api/font/my-',F),('/api/font/my-..',F),('/api/font/my-a/b',F),('/api/font/my-'+'a'*41,F),('/api/font/my-x',b'<html>'*99),('/api/font/my-x',b'OTTO')]: assert c.q(u,b)[0]==400,u
    y=json.loads(lay('three')); y['style']={'look':{'f':'my-Cool-Font'}}; J=lambda: json.dumps(y,separators=(',',':')); assert c.q('/api/save',J())[0]==200 and c.q('/api/unfont/my-Cool-Font','')[0]==409; y['style']={}; c.q('/api/save',J()); assert c.q('/api/unfont/my-Cool-Font','')[1]==[] and c.q('/font/my-Cool-Font')[0]==404
    for i in range(20): assert c.q('/api/font/my-%d'%i,F[:200])[0]==200
    assert c.q('/api/font/my-20',F[:200])[0]==409 and c.q('/api/font/my-3',F[:300])[0]==200 and len(c.q('/api/fonts')[1])==20
    y['icons']={'PPSA%05d'%i:123456 for i in range(150)}; s,a=c.q('/api/save',J()); assert s==200,a; e=open(c.live,'rb').read(); assert b'"icons":{}' in e and len(e)==len(stock) and len(c.q('/live')[1]['icons'])==150; c.end()
def again():  # the page's restart button: once, and not over an open game
    c=Con(9114,cfg=lay('three')).go(); c.inject(True); time.sleep(3); g=c.r+'/mnt/sandbox/CUSA00001_000'; os.mkdir(g); assert c.q('/api/restart','',{})[0]==403; a=c.q('/api/restart','')[1]; assert a['restarting']; time.sleep(2.2); assert c.pid()==100 and c.st()['open']=='CUSA00001'; os.rmdir(g); time.sleep(1.6); assert c.pid()==102; s,a=c.q('/api/restart',''); assert s==409 and 'Wait' in a['error'] and not c.st()['restarting'],(s,a); c.inject(True); time.sleep(5); a=c.st(); assert c.pid()==102 and a['on'] and not a['restarting'] and c.ours(),a; time.sleep(1.5); assert c.q('/api/restart','')[0]==200; time.sleep(2.5); assert c.pid()==104; c.end()
def theme():  # a theme applied in PS5 Themes: one restart, when it is complete and nothing is open
    c=Con(9120,cfg=lay('three')); T=c.r+'/data/ps5-theme/'; os.makedirs(T)
    def put(f,s,ago=0): open(T+f+'.x','w').write(s); os.utime(T+f+'.x',(time.time()-ago,)*2); os.replace(T+f+'.x',T+f)
    act=lambda n,ago=0: put('active',n,ago); done=lambda n,ago=0: put('live','theme\t'+n+'\ntarget\t/x\n',ago)
    act('one'); done('one'); c.go(); c.inject(True); time.sleep(5); assert c.pid()==100,'the theme from the start does not count'
    done('one'); time.sleep(3.5); assert c.pid()==100,'new places covered, same theme'
    act('two'); time.sleep(3.5); assert c.pid()==100 and not c.st()['restarting'],'still being applied'
    done('one'); time.sleep(3.2); assert c.pid()==100,'that was the old one'
    done('two'); assert until(lambda: c.pid()==102,7); c.inject(True)
    act('two'); done('two'); time.sleep(9.5); assert c.pid()==102 and c.st()['on'],'written again for the new home screen: no second restart'
    g=c.r+'/mnt/sandbox/THEM00001_000'; os.mkdir(g); act('two'); done('two'); time.sleep(5); a=c.st(); assert c.pid()==102 and a['restarting'] and a['open']=='THEM00001',a
    os.rmdir(g); assert until(lambda: c.pid()==104,5); c.inject(True); time.sleep(5)
    act('three'); time.sleep(1.2); act('four'); done('four'); assert until(lambda: c.pid()==106,9); c.inject(True); time.sleep(8); assert c.pid()==106,'two in a row: one restart'
    act(''); os.unlink(T+'live'); time.sleep(4); os.unlink(T+'active'); time.sleep(3); assert c.pid()==106 and c.st()['on']; assert open(c.r+'/data/home-tabs/log.txt').read().count('a new theme is in place')==3; c.end()
def walls():  # a wallpaper per tab: checked, stored, served; and the home screen hears when a game is open
    c=Con(9115,cfg=lay('three')).go(); import struct
    png=lambda w,h,n=5000000: b'\x89PNG\r\n\x1a\n\0\0\0\rIHDR'+struct.pack('>II',w,h)+b'w'*n; p=png(1920,1080)
    for t in ('game','media','t1','t123'): assert c.q('/api/wall/'+t,p)[0]==200 and c.q('/wall/%s?v=3'%t)[1]==p,t
    assert open(c.r+'/data/home-tabs/walls/t1.png','rb').read()==p
    for u,b in [('/api/wall/t1',png(1919,1080)),('/api/wall/t1',png(1920,1081)),('/api/wall/t1',b'GIF89a'*50),('/api/wall/t1',p[:30]),('/api/wall/../x',p),('/api/wall/t',p),('/api/wall/t1234',p),('/api/wall/tx',p),('/api/wall/',p)]: assert c.q(u,b)[0]==400,u
    assert c.q('/api/wall/t1',p,{})[0]==403 and c.q('/wall/t9')[0]==404 and c.q('/wall/../config')[0]==404
    k=socket.create_connection(('127.0.0.1',c.port)); k.sendall(b'POST /api/wall/t1 HTTP/1.1\r\nHost: 1.1.1.1\r\nX-Home-Tabs: 1\r\nContent-Length: 11534336\r\n\r\n'); assert b' 413 ' in k.recv(200)[:20]; k.close()
    def opened():
        k=http.client.HTTPConnection('127.0.0.1',c.port,timeout=5); k.request('GET','/live'); a=k.getresponse(); a.read(); return a.getheader('X-Open')
    assert opened() is None; g=c.r+'/mnt/sandbox/PPSA01547_000'; os.mkdir(g); time.sleep(2.2); assert opened()=='1'; os.rmdir(g); time.sleep(2.2); assert opened() is None
    y=json.loads(lay('three')); y['apps']['-']='PPSA01547'; y['walls']={'t1':5}; assert c.q('/api/save',json.dumps(y,separators=(',',':')))[0]==200 and b'"walls":{"t1":5}' in open(c.live,'rb').read(); c.end()
def music():  # the owner's menu music goes into the theme that is on, and the theme's own comes back
    c=Con(9113).go(); T=c.r+'/data/ps5-theme/'; G=bytes.fromhex("d242e147ba368d4d88fc61654f8c836c"); song=lambda k: b'RIFF\0\0\0\0WAVEfmt '+b'\0'*28+G+k*3000000; A,B,O=song(b'a'),song(b'b'),song(b'o')
    assert c.q('/api/music')[1]=={'theme':'','can':False,'own':False,'name':''} and c.q('/api/music',A)[0]==409 and c.q('/api/music/head')[0]==404
    D=T+'themes/my-theme.2/files/system_ex/vsh_asset'; os.makedirs(D); f=D+'/bgm_home.at9'; open(f,'wb').write(O); act=lambda s: open(T+'active','w').write(s); rd=lambda: open(f,'rb').read(); act('my-theme.2\n')
    os.makedirs(c.r+'/system_ex/vsh_asset'); open(c.r+'/system_ex/vsh_asset/bgm_home.at9','wb').write(O); assert c.q('/api/music/head')[1]==O[:1024] and b'ATRAC9' in c.q('/atrac9.js')[1]
    assert c.q('/api/music')[1]=={'theme':'my-theme.2','can':True,'own':False,'name':''} and c.q('/api/music/back','')[0]==409 and c.q('/api/music',b'ID3'+b'x'*5000)[0]==400 and c.q('/api/music',A,{})[0]==403 and rd()==O
    assert c.q('/api/music/name','x')[0]==409; c.q('/api/music',A); nm='Miku "39" \u30df\u30af'; assert c.q('/api/music/name',nm.encode())[1]['name']==nm and c.q('/api/music')[1]['name']==nm and c.q('/api/music/name','x'*301)[0]==409
    assert c.q('/api/music',A)[1]['own'] and rd()==A and c.q('/api/music')[1]['name']=='' and c.q('/api/music',B)[1]['own'] and rd()==B and not c.q('/api/music/back','')[1]['own'] and rd()==O
    c.q('/api/music',A); N=song(b'n'); open(f,'wb').write(N); assert not c.q('/api/music')[1]['own']; c.q('/api/music',B); c.q('/api/music/back',''); assert rd()==N   # the theme was updated in between
    os.unlink(f); assert c.q('/api/music',A)[0]==200 and rd()==A; c.q('/api/music/back',''); assert not os.path.exists(f) and os.listdir(D)==[]
    for s in ['../../x','a/b','..','','.x','x'*90]: act(s); assert c.q('/api/music')[1]['theme']=='' and c.q('/api/music',A)[0]==409,s
    c.end()
bad=[]
def run(f):
    try: f(); print('PASS',f.__name__,flush=True)
    except BaseException as e: import traceback; bad.append(1); print('FAIL',f.__name__,traceback.format_exc(),flush=True)
T=[threading.Thread(target=run,args=(f,)) for f in (page,boot,late,crash,game,update,none,live,trial,refused,pics,own,music,again,walls,theme,calm,paused,hub)]; [t.start() for t in T]; [t.join() for t in T]; sys.exit(bool(bad))
