// Per-process record of the Windows functions the program itself calls.
// Every function import of every module outside C:\Windows is redirected, in the import table, to a small thunk that
// sets a flag byte and jumps to the original function. The flags live in a file mapping, so they survive a crash.
// Functions obtained with GetProcAddress by such modules (also delay-loaded imports) get a thunk as well.
// COM / WinRT: class ids passed to CoCreateInstance and class names passed to RoGetActivationFactory.
'use strict';
const FLAGS = %FLAGS_PATH%, MAX = 65536;
const k32 = Process.getModuleByName('kernel32.dll');
const fn = (n, r, a) => new NativeFunction(k32.getExportByName(n), r, a);
const CreateFileW = fn('CreateFileW', 'pointer', ['pointer', 'uint32', 'uint32', 'pointer', 'uint32', 'uint32', 'pointer']);
const CreateFileMappingW = fn('CreateFileMappingW', 'pointer', ['pointer', 'pointer', 'uint32', 'uint32', 'uint32', 'pointer']);
const MapViewOfFile = fn('MapViewOfFile', 'pointer', ['pointer', 'uint32', 'uint32', 'uint32', 'size_t']);
const hf = CreateFileW(Memory.allocUtf16String(FLAGS), 0xC0000000, 3, NULL, 2, 0x80, NULL);
const hm = CreateFileMappingW(hf, NULL, 4, 0, MAX, NULL);
const flags = MapViewOfFile(hm, 2, 0, 0, MAX);
if (flags.isNull()) throw new Error('no flag mapping');

const isSystem = p => p.toLowerCase().startsWith('c:\\windows\\');
let count = 0, page = null, off = 0;
const pages = [], byKey = new Map();
function thunk(target, dll, name, via) {
  const key = dll + '!' + name + '@' + target;
  if (byKey.has(key)) return byKey.get(key);
  if (count >= MAX) return null;
  if (page === null || off + 32 > Process.pageSize) { page = Memory.alloc(Process.pageSize); Memory.protect(page, Process.pageSize, 'rwx'); pages.push(page); off = 0; }
  const id = count++, t = page.add(off); off += 32;
  // push rax; mov rax, &flag; mov byte [rax], 1; pop rax; jmp [rip+3] -> qword at +24   (CPU flags untouched)
  t.writeByteArray([0x50, 0x48, 0xB8]); t.add(3).writePointer(flags.add(id));
  t.add(11).writeByteArray([0xC6, 0x00, 0x01, 0x58, 0xFF, 0x25, 0x03, 0x00, 0x00, 0x00, 0x90, 0x90, 0x90]);
  t.add(24).writePointer(target);
  const owner = Process.findModuleByAddress(target);
  send({ t: 'imp', id, dll: dll.toLowerCase(), name, via, owner: owner ? owner.name.toLowerCase() : null });
  byKey.set(key, t);
  return t;
}
const code = p => { const r = Process.findRangeByAddress(p); return r !== null && r.protection.indexOf('x') >= 0; };
const done = new Set();
function patch(m) {
  const p = m.path.toLowerCase();
  if (done.has(p)) return; done.add(p);
  send({ t: 'mod', path: m.path, system: isSystem(p) });
  if (isSystem(p) || !p.endsWith('.exe') && !p.endsWith('.dll') || p.indexOf('frida') >= 0) return;
  let n = 0;
  for (const i of m.enumerateImports()) {
    if (!i.slot || !i.address || i.address.isNull() || !i.module) continue;
    const owner = Process.findModuleByAddress(i.address);
    if (owner === null || !isSystem(owner.path) || !code(i.address)) continue;
    const t = thunk(i.address, i.module, i.name, 'import'); if (t === null) continue;
    try { Memory.protect(i.slot, 8, 'rw-'); i.slot.writePointer(t); n++; } catch (e) { send({ t: 'err', m: String(e) }); }
  }
  send({ t: 'patched', path: m.path, n });
}
for (const m of Process.enumerateModules()) patch(m);
Process.attachModuleObserver({ onAdded(m) { patch(m); } });

const callerIsProgram = ra => { const m = Process.findModuleByAddress(ra); return m !== null && !isSystem(m.path) && m.path.toLowerCase().indexOf('frida') < 0; };
// kernel32!GetProcAddress tail-jumps to kernelbase!GetProcAddressForCaller, so the return address is the program's
const kb = Process.getModuleByName('kernelbase.dll');
Interceptor.attach(kb.findExportByName('GetProcAddressForCaller') || kb.getExportByName('GetProcAddress'), {
  onEnter(a) {
    this.ok = false;
    if (!callerIsProgram(this.returnAddress)) return;
    this.ok = true; this.h = a[0];
    this.name = a[1].compare(ptr(0x10000)) < 0 ? '#' + a[1].toInt32() : a[1].readUtf8String();
  },
  onLeave(r) {
    if (!this.ok) return;
    const m = Process.findModuleByAddress(this.h);
    if (r.isNull()) { send({ t: 'gpa_null', dll: m ? m.name.toLowerCase() : null, name: this.name }); return; }
    const o = Process.findModuleByAddress(r);
    if (m === null || o === null || !isSystem(o.path) || !code(r)) return;
    const t = thunk(ptr(r.toString()), m.name, this.name, 'getprocaddress'); if (t !== null) r.replace(t);
  }
});
const guid = p => { const h = (v, n) => v.toString(16).padStart(n, '0'); const b = new Uint8Array(p.add(8).readByteArray(8)); const x = Array.from(b).map(v => h(v, 2)).join('');
  return `{${h(p.readU32(), 8)}-${h(p.add(4).readU16(), 4)}-${h(p.add(6).readU16(), 4)}-${x.slice(0, 4)}-${x.slice(4)}}`; };
function com(m) {
  if (m.name.toLowerCase() !== 'combase.dll') return;
  const hook = (n, what, get) => { const a = m.findExportByName(n); if (a) Interceptor.attach(a, { onEnter(x) { if (!callerIsProgram(this.returnAddress)) return; this.v = get(x); }, onLeave(r) { if (this.v) send({ t: 'com', api: what, cls: this.v, hr: r.toUInt32() >>> 0 }); } }); };
  hook('CoCreateInstance', 'CoCreateInstance', x => guid(x[0]));
  hook('CoGetClassObject', 'CoGetClassObject', x => guid(x[0]));
}
const cb = Process.findModuleByName('combase.dll'); if (cb) com(cb);
Process.attachModuleObserver({ onAdded(m) { com(m); } });
send({ t: 'ready', count });
