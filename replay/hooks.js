// what makes LYNX quit: the window messages that can close or move a window, and the call stack where the program is asked to end
const app = Process.getModuleByName(APP), user = Process.getModuleByName('user32.dll');
const names = {0x10: 'WM_CLOSE', 0x11: 'QUERYENDSESSION', 0x12: 'WM_QUIT', 0x112: 'SYSCOMMAND', 0xa1: 'NCLDOWN', 0xa2: 'NCLUP', 0xa3: 'NCLDBL', 0x201: 'LDOWN', 0x202: 'LUP', 0x203: 'LDBL', 0x104: 'SYSKEYDOWN', 0x105: 'SYSKEYUP', 0x106: 'SYSCHAR', 0x100: 'KEYDOWN', 0x231: 'ENTERSIZEMOVE', 0x232: 'EXITSIZEMOVE'};
const text = new NativeFunction(user.getExportByName('GetWindowTextW'), 'int', ['pointer', 'pointer', 'int']);
const pos = new NativeFunction(user.getExportByName('GetCursorPos'), 'int', ['pointer']);
const buf = Memory.alloc(400), pt = Memory.alloc(8);
function title(h) { buf.writeU16(0); text(h, buf, 190); pos(pt); return JSON.stringify(buf.readUtf16String()) + ' cursor ' + pt.readS32() + ',' + pt.add(4).readS32(); }
function say(how, h, m, w, l) { const n = names[m]; if (n !== undefined) send(how + ' ' + n + ' w=' + w + ' l=' + l + ' ' + h + ' ' + title(h)); }
Interceptor.attach(user.getExportByName('DispatchMessageW'), { onEnter(a) { const p = a[0]; say('dispatch', p.readPointer(), p.add(8).readU32(), p.add(16).readPointer(), p.add(24).readPointer()); } });
Interceptor.attach(user.getExportByName('DefWindowProcW'), { onEnter(a) { say('default', a[0], a[1].toUInt32(), a[2], a[3]); } });
function stack(what) { return function () { const t = Thread.backtrace(this.context, Backtracer.ACCURATE).map(x => { const m = Process.findModuleByAddress(x); return m ? m.name + '+0x' + x.sub(m.base).toString(16) : x.toString(); }); send('CALL ' + what + ' from ' + t.join(' ')); }; }
for (const [at, what] of ADDR) Interceptor.attach(app.base.add(at), { onEnter: stack(what) });
Interceptor.attach(user.getExportByName('PostQuitMessage'), { onEnter: stack('PostQuitMessage') });
send('hooks in place');
