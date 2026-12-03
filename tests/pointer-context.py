import json,os,subprocess,time
from pathlib import Path
from gi.repository import Gio,GLib
root=Path(os.environ['POINTER_TEST_OUTPUT'])
root.mkdir(parents=True,exist_ok=True)
mutter=Path(os.environ['POINTER_TEST_MUTTER'])
log=(root/'native-mutter.log').open('w')
p=subprocess.Popen([str(mutter),'--headless','--no-x11','--virtual-monitor=960x720@240','--virtual-monitor=960x720@120','--wayland-display=mouse-gate-test'],stdout=log,stderr=log)
bus=Gio.bus_get_sync(Gio.BusType.SESSION,None)
def call(dest,path,interface,method,signature=None,args=()):
 return bus.call_sync(dest,path,interface,method,GLib.Variant(signature,args) if signature else None,None,Gio.DBusCallFlags.NONE,1000,None).unpack()
def context():return call('org.gnome.Mutter.DisplayConfig','/org/gnome/Mutter/DisplayConfig','org.gnome.Mutter.DisplayConfig','GetPointerContext')
def pump(delay=.08):
 end=time.monotonic()+delay
 while time.monotonic()<end:
  while GLib.MainContext.default().pending():GLib.MainContext.default().iteration(False)
  time.sleep(.002)
try:
 for _ in range(150):
  if p.poll() is not None:raise RuntimeError('private Mutter exited: '+(root/'native-mutter.log').read_text()[-3000:])
  try:
   context();break
  except GLib.Error:time.sleep(.02)
 else:raise RuntimeError('private Mutter startup timeout')
 owner=call('org.freedesktop.DBus','/org/freedesktop/DBus','org.freedesktop.DBus','GetNameOwner','(s)',('org.gnome.Mutter.RemoteDesktop',))[0]
 owner_pid=call('org.freedesktop.DBus','/org/freedesktop/DBus','org.freedesktop.DBus','GetConnectionUnixProcessID','(s)',(owner,))[0]
 assert owner_pid==p.pid,(owner_pid,p.pid,'refusing input outside our private headless compositor')
 signals=[]
 bus.signal_subscribe('org.gnome.Mutter.DisplayConfig','org.gnome.Mutter.DisplayConfig','PointerContextChanged','/org/gnome/Mutter/DisplayConfig',None,Gio.DBusSignalFlags.NONE,lambda *a:signals.append(a[-1].unpack()))
 session=call('org.gnome.Mutter.RemoteDesktop','/org/gnome/Mutter/RemoteDesktop','org.gnome.Mutter.RemoteDesktop','CreateSession')[0]
 def input_call(method,signature=None,args=()):return call('org.gnome.Mutter.RemoteDesktop',session,'org.gnome.Mutter.RemoteDesktop.Session',method,signature,args)
 input_call('Start')
 def move(dx,dy):input_call('NotifyPointerMotionRelative','(dd)',(dx,dy));pump()
 move(-5000,-5000);move(100,100);left=context()
 move(1200,0);right=context()
 assert round(left[0])==240 and round(right[0])==120,(left,right)
 move(-5000,-5000);move(100,100)
 client=subprocess.Popen([os.environ['POINTER_TEST_CLIENT']],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
 def command(text):client.stdin.write(text+'\n');client.stdin.flush();pump(.1)
 pump(.2)
 command('lock')
 for _ in range(60):
  if context()[1]:break
  move(25,0)
 captured=context();assert captured[1],('capture not detected',captured)
 command('unlock');released=context();assert not released[1],released
 assert any(item[1] for item in signals),signals
 assert any(round(item[0])==120 for item in signals),signals
 command('quit');client.wait(2)
 output={'left':left,'right':right,'captured':captured,'released':released,'signals':signals,'private_compositor_pid':p.pid,'client':'native Wayland lock protocol','status':'PASS'}
 (root/'native-context.json').write_text(json.dumps(output,indent=2)+'\n');print(json.dumps(output,indent=2))
finally:
 if 'client' in globals() and client.poll() is None:client.terminate();client.wait(2)
 p.terminate()
 try:p.wait(5)
 except subprocess.TimeoutExpired:p.kill();p.wait()
 log.close()
