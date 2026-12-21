// Frida agent: records which exported functions of Windows system DLLs a process calls, and who calls them.
// Every exported function of every DLL under C:\Windows\ (loaded now or later) gets a hook. The first MAX_SAMPLES calls
// classify the caller (return address) as 'system' (a module under C:\Windows\), 'module' (any other module: the
// application, its libraries, the .NET runtime) or 'nomodule' (code outside any module, e.g. JIT-compiled managed code
// calling through P/Invoke); then the hook is removed, so hot functions cost almost nothing afterwards.
'use strict';

const MAX_SAMPLES = 8;
// functions that must not be hooked: exception dispatch, context switching, unwinding, stack probes, setjmp/longjmp
const SKIP = new Set([
  'ntdll.dll!KiUserExceptionDispatcher', 'ntdll.dll!KiUserApcDispatcher', 'ntdll.dll!KiUserCallbackDispatcher',
  'ntdll.dll!KiRaiseUserExceptionDispatcher', 'ntdll.dll!KiUserInvertedFunctionTable', 'ntdll.dll!LdrInitializeThunk',
  'ntdll.dll!RtlUserThreadStart', 'ntdll.dll!NtContinue', 'ntdll.dll!ZwContinue', 'ntdll.dll!NtContinueEx',
  'ntdll.dll!ZwContinueEx', 'ntdll.dll!RtlRestoreContext', 'ntdll.dll!RtlCaptureContext', 'ntdll.dll!RtlCaptureContext2',
  'ntdll.dll!RtlUnwind', 'ntdll.dll!RtlUnwindEx', 'ntdll.dll!RtlVirtualUnwind', 'ntdll.dll!RtlVirtualUnwind2',
  'ntdll.dll!RtlLookupFunctionEntry', 'ntdll.dll!RtlRaiseException', 'ntdll.dll!NtRaiseException',
  'ntdll.dll!ZwRaiseException', 'ntdll.dll!RtlDispatchException', 'ntdll.dll!__C_specific_handler',
  'ntdll.dll!__chkstk', 'ntdll.dll!_chkstk', 'ntdll.dll!_setjmp', 'ntdll.dll!_setjmpex', 'ntdll.dll!longjmp',
  'ntdll.dll!NtTestAlert', 'ntdll.dll!ZwTestAlert', 'ntdll.dll!RtlExitUserThread', 'ntdll.dll!RtlExitUserProcess',
  'ntdll.dll!NtTerminateProcess', 'ntdll.dll!ZwTerminateProcess', 'ntdll.dll!NtTerminateThread',
  'ntdll.dll!ZwTerminateThread', 'ntdll.dll!RtlGetCurrentPeb', 'ntdll.dll!NtCurrentTeb',
  'kernelbase.dll!RaiseException', 'kernel32.dll!RaiseException', 'kernelbase.dll!ExitProcess',
  'kernel32.dll!ExitProcess', 'kernelbase.dll!ExitThread', 'kernel32.dll!ExitThread',
  'kernelbase.dll!TerminateProcess', 'kernel32.dll!TerminateProcess',
]);
const SKIP_ANY_DLL = new Set(['_setjmp', '_setjmpex', 'setjmp', 'longjmp', '__chkstk', '_chkstk', '_alloca_probe',
  '__CxxFrameHandler', '__CxxFrameHandler2', '__CxxFrameHandler3', '__CxxFrameHandler4', '__C_specific_handler',
  '_CxxThrowException', '__GSHandlerCheck', '__GSHandlerCheck_EH', '__GSHandlerCheck_EH4', '__GSHandlerCheck_SEH',
  '_local_unwind', '_local_unwind2', '_global_unwind2', '_except_handler2', '_except_handler3', '_except_handler4_common',
  '__report_gsfailure', '_abnormal_termination', 'abort', 'exit', '_exit', '_Exit', 'quick_exit', 'terminate']);

// infrastructure functions Frida's own runtime uses (heap, locks, TLS, last error, memory protection, thread suspension
// and context, waits, timers, memory copy): hooking them can deadlock or crash the process, so they are not hooked and
// are reported as not instrumented.
const INFRA = new Set([
  'RtlAllocateHeap', 'RtlFreeHeap', 'RtlReAllocateHeap', 'RtlSizeHeap', 'RtlEnterCriticalSection', 'RtlLeaveCriticalSection',
  'RtlTryEnterCriticalSection', 'RtlAcquireSRWLockExclusive', 'RtlAcquireSRWLockShared', 'RtlReleaseSRWLockExclusive',
  'RtlReleaseSRWLockShared', 'RtlTryAcquireSRWLockExclusive', 'RtlTryAcquireSRWLockShared', 'RtlSleepConditionVariableSRW',
  'RtlSleepConditionVariableCS', 'RtlWakeConditionVariable', 'RtlWakeAllConditionVariable', 'RtlGetLastWin32Error',
  'RtlSetLastWin32Error', 'RtlRestoreLastWin32Error', 'RtlFlsGetValue', 'RtlFlsSetValue', 'RtlCopyMemory', 'RtlMoveMemory',
  'RtlFillMemory', 'RtlZeroMemory', 'RtlCompareMemory', 'RtlQueryPerformanceCounter', 'RtlGetCurrentProcessorNumber',
  'NtProtectVirtualMemory', 'ZwProtectVirtualMemory', 'NtFlushInstructionCache', 'ZwFlushInstructionCache',
  'NtQueryVirtualMemory', 'ZwQueryVirtualMemory', 'NtAllocateVirtualMemory', 'ZwAllocateVirtualMemory',
  'NtFreeVirtualMemory', 'ZwFreeVirtualMemory', 'NtGetContextThread', 'ZwGetContextThread', 'NtSetContextThread',
  'ZwSetContextThread', 'NtSuspendThread', 'ZwSuspendThread', 'NtResumeThread', 'ZwResumeThread',
  'NtWaitForSingleObject', 'ZwWaitForSingleObject', 'NtWaitForMultipleObjects', 'ZwWaitForMultipleObjects',
  'NtDelayExecution', 'ZwDelayExecution', 'NtYieldExecution', 'ZwYieldExecution', 'NtQueryPerformanceCounter',
  'ZwQueryPerformanceCounter', 'NtSetEvent', 'ZwSetEvent', 'NtClearEvent', 'ZwClearEvent',
  'HeapAlloc', 'HeapFree', 'HeapReAlloc', 'HeapSize', 'GetProcessHeap', 'EnterCriticalSection', 'LeaveCriticalSection',
  'TryEnterCriticalSection', 'AcquireSRWLockExclusive', 'AcquireSRWLockShared', 'ReleaseSRWLockExclusive',
  'ReleaseSRWLockShared', 'TryAcquireSRWLockExclusive', 'TryAcquireSRWLockShared', 'SleepConditionVariableSRW',
  'SleepConditionVariableCS', 'WakeConditionVariable', 'WakeAllConditionVariable', 'TlsGetValue', 'TlsSetValue',
  'TlsGetValue2', 'FlsGetValue', 'FlsSetValue', 'FlsGetValue2', 'GetLastError', 'SetLastError', 'VirtualProtect', 'VirtualProtectEx',
  'VirtualQuery', 'VirtualQueryEx', 'VirtualAlloc', 'VirtualAllocEx', 'VirtualFree', 'VirtualFreeEx', 'FlushInstructionCache',
  'GetCurrentThread', 'GetCurrentThreadId', 'GetCurrentProcess', 'GetCurrentProcessId', 'Sleep', 'SleepEx',
  'SwitchToThread', 'WaitForSingleObject', 'WaitForSingleObjectEx', 'WaitForMultipleObjects', 'WaitForMultipleObjectsEx',
  'SetEvent', 'ResetEvent', 'SuspendThread', 'ResumeThread', 'GetThreadContext', 'SetThreadContext',
  'QueryPerformanceCounter', 'QueryPerformanceFrequency', 'GetTickCount', 'GetTickCount64',
  'malloc', 'free', 'calloc', 'realloc', '_malloc_base', '_free_base', '_calloc_base', '_realloc_base', '_msize',
  'memcpy', 'memmove', 'memset', 'memcmp', 'memchr', '_errno', '__doserrno',
]);
let nInfra = 0;

const hooked = new Set();          // module paths already processed
const modmap = new ModuleMap();
let nHooks = 0, nFailed = 0;

function callerClass(addr) {
  let m = modmap.find(addr);
  if (m === null) { modmap.update(); m = modmap.find(addr); }
  if (m === null) return 'nomodule';
  return m.path.toLowerCase().startsWith('c:\\windows\\') ? 'system' : 'module';
}

function hookModule(m) {
  const path = m.path.toLowerCase();
  if (hooked.has(path)) return;
  hooked.add(path);
  if (!path.startsWith('c:\\windows\\') || !path.endsWith('.dll')) return;
  const dll = m.name.toLowerCase();
  let exps;
  try { exps = m.enumerateExports(); } catch (e) { return; }
  const byAddr = new Map();      // aliases: several names, one address
  for (const e of exps) {
    if (e.type !== 'function' || SKIP.has(dll + '!' + e.name) || SKIP_ANY_DLL.has(e.name)) continue;
    if (INFRA.has(e.name) || e.name.startsWith('Interlocked')) { nInfra++; continue; }
    // forwarded exports are resolved by Frida to the target DLL's function: count that function under its own DLL only
    if (e.address.compare(m.base) < 0 || e.address.compare(m.base.add(m.size)) >= 0) continue;
    // labels inside a function, exported for the kernel's fault handling (not functions; hooking them patches mid-code)
    if (e.name.startsWith('ExpInterlocked') || e.name.startsWith('RtlpInterlocked')) continue;
    const k = e.address.toString();
    if (!byAddr.has(k)) byAddr.set(k, { address: e.address, names: [] });
    byAddr.get(k).names.push(e.name);
  }
  for (const { address, names } of byAddr.values()) {
    const state = { calls: 0, classes: new Set(), listener: null };
    try {
      // probe form (a function, not {onEnter}): Frida does not replace the return address, so calls made from a
      // hooked function (including tail calls) still see their real caller; the caller is read from the stack top
      state.listener = Interceptor.attach(address, function () {
          if (state.calls >= MAX_SAMPLES) return;
          state.calls++;
          const c = callerClass(this.context.sp.readPointer());
          if (!state.classes.has(c)) {
            state.classes.add(c);
            send({ t: 'call', dll: dll, names: names, caller: c });
          }
          if (state.calls === MAX_SAMPLES && state.listener !== null) {
            const l = state.listener; state.listener = null;
            setTimeout(() => { try { l.detach(); } catch (e) {} }, 0);
          }
      });
      nHooks++;
    } catch (e) {
      nFailed++;
    }
  }
}

function scan() { for (const m of Process.enumerateModules()) hookModule(m); }

scan();
if (typeof Process.attachModuleObserver === 'function') {
  Process.attachModuleObserver({ onAdded(m) { modmap.update(); hookModule(m); } });
} else {
  // older Frida: rescan after every LdrLoadDll
  const ldr = Process.getModuleByName('ntdll.dll').getExportByName('LdrLoadDll');
  Interceptor.attach(ldr, { onLeave() { setTimeout(() => { modmap.update(); scan(); }, 0); } });
}
send({ t: 'ready', hooks: nHooks, failed: nFailed, not_instrumented: nInfra, modules: hooked.size });
setInterval(() => send({ t: 'stats', hooks: nHooks, failed: nFailed }), 30000);
