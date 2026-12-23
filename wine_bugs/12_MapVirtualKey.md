# MapVirtualKey 对小键盘的键返回 0

| | |
|---|---|
| 建议的英文标题 | winex11: MapVirtualKeyEx() returns 0 for numeric keypad keys and made-up scan codes for others |
| 组件 | winex11.drv |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/winex11.drv/keyboard.c`**，函数 `X11DRV_MapVirtualKeyEx`，第 2425–2563 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/winex11.drv/keyboard.c#L2425-L2563)）。Wine 11.19 中这个函数的其他部分有改动，加粗的几行逻辑相同。

<pre>
   2425  UINT X11DRV_MapVirtualKeyEx( UINT wCode, UINT wMapType, HKL hkl )
   2426  {
   2427      UINT ret = 0;
   2428      int keyc;
   2429      Display *display = thread_init_display();
   2430  
   2431      TRACE("wCode=0x%x, wMapType=%d, hkl %p\n", wCode, wMapType, hkl);
   2432  
   2433      pthread_mutex_lock( &amp;kbd_mutex );
   2434  
   2435      switch(wMapType)
   2436      {
   2437          case MAPVK_VK_TO_VSC: /* vkey-code to scan-code */
   2438          case MAPVK_VK_TO_VSC_EX:
   2439              switch (wCode)
   2440              {
   2441                  case VK_SHIFT: wCode = VK_LSHIFT; break;
   2442                  case VK_CONTROL: wCode = VK_LCONTROL; break;
   2443                  case VK_MENU: wCode = VK_LMENU; break;
   2444              }
   2445  
   2446              /* let's do vkey -&gt; keycode -&gt; scan */
   2447              for (keyc = min_keycode; keyc &lt;= max_keycode; keyc++)
   2448              {
<b>►  2449                  if ((keyc2vkey[keyc] &amp; 0xFF) == wCode)</b>
   2450                  {
<b>►  2451                      ret = keyc2scan( keyc, 0 ) &amp; 0xFF;</b>
   2452                      break;
   2453                  }
   2454              }
   2455  
   2456              /* set scan code prefix */
   2457              if (wMapType == MAPVK_VK_TO_VSC_EX &amp;&amp;
   2458                  (wCode == VK_RCONTROL || wCode == VK_RMENU))
   2459                  ret |= 0xe000;
   2460              break;
   2461  
   2462          case MAPVK_VSC_TO_VK: /* scan-code to vkey-code */
   2463          case MAPVK_VSC_TO_VK_EX:
   2464  
   2465              /* let's do scan -&gt; keycode -&gt; vkey */
   2466              for (keyc = min_keycode; keyc &lt;= max_keycode; keyc++)
<b>►  2467                  if ((keyc2scan( keyc, 0 ) &amp; 0xFF) == (wCode &amp; 0xFF))</b>
<b>►  2468                  {</b>
<b>►  2469                      ret = keyc2vkey[keyc] &amp; 0xFF;</b>
<b>►  2470                      /* Only stop if it's not a numpad vkey; otherwise keep</b>
<b>►  2471                         looking for a potential better vkey. */</b>
<b>►  2472                      if (ret &amp;&amp; (ret &lt; VK_NUMPAD0 || VK_DIVIDE &lt; ret))</b>
<b>►  2473                          break;</b>
   2474                  }
   2475  
   2476              if (wMapType == MAPVK_VSC_TO_VK)
   2477                  switch (ret)
   2478                  {
   2479                      case VK_LSHIFT:
   2480                      case VK_RSHIFT:
   2481                          ret = VK_SHIFT; break;
   2482                      case VK_LCONTROL:
   2483                      case VK_RCONTROL:
   2484                          ret = VK_CONTROL; break;
   2485                      case VK_LMENU:
   2486                      case VK_RMENU:
   2487                          ret = VK_MENU; break;
   2488                  }
   2489  
   2490              break;
   2491  
   2492          case MAPVK_VK_TO_CHAR: /* vkey-code to unshifted ANSI code */
   2493          {
   2494              /* let's do vkey -&gt; keycode -&gt; (XLookupString) ansi char */
   2495              XKeyEvent e;
   2496              KeySym keysym;
   2497              int len;
   2498              char s[10];
   2499  
   2500              /* VK_A to VK_Z just return the uppercase letter regardless of the layout */
   2501              if (wCode &gt;= 'A' &amp;&amp; wCode &lt;= 'Z')
   2502              {
   2503                  ret = wCode;
   2504                  break;
   2505              }
   2506  
   2507              e.display = display;
   2508              e.state = 0;
   2509              e.keycode = 0;
   2510              e.type = KeyPress;
   2511  
   2512              /* We exit on the first keycode found, to speed up the thing. */
   2513              for (keyc=min_keycode; (keyc&lt;=max_keycode) &amp;&amp; (!e.keycode) ; keyc++)
   2514              { /* Find a keycode that could have generated this virtual key */
   2515                  if  ((keyc2vkey[keyc] &amp; 0xFF) == wCode)
   2516                  { /* We filter the extended bit, we don't know it */
   2517                      e.keycode = keyc; /* Store it temporarily */
   2518                      if ((EVENT_event_to_vkey(0,&amp;e) &amp; 0xFF) != wCode) {
   2519                          e.keycode = 0; /* Wrong one (ex: because of the NumLock
   2520                                            state), so set it to 0, we'll find another one */
   2521                      }
   2522                  }
   2523              }
   2524  
   2525              if ((wCode&gt;=VK_NUMPAD0) &amp;&amp; (wCode&lt;=VK_NUMPAD9))
   2526                  e.keycode = XKeysymToKeycode(e.display, wCode-VK_NUMPAD0+XK_KP_0);
   2527  
   2528              /* Windows always generates VK_DECIMAL for Del/. on keypad while some
   2529               * X11 keyboard layouts generate XK_KP_Separator instead of XK_KP_Decimal
   2530               * in order to produce a locale dependent numeric separator.
   2531               */
   2532              if (wCode == VK_DECIMAL || wCode == VK_SEPARATOR)
   2533              {
   2534                  e.keycode = XKeysymToKeycode(e.display, XK_KP_Separator);
   2535                  if (!e.keycode)
   2536                      e.keycode = XKeysymToKeycode(e.display, XK_KP_Decimal);
   2537              }
   2538  
   2539              if (!e.keycode)
   2540              {
   2541                  WARN("Unknown virtual key %X !!!\n", wCode);
   2542                  break;
   2543              }
   2544              TRACE("Found keycode %u\n",e.keycode);
   2545  
   2546              len = XLookupString(&amp;e, s, sizeof(s), &amp;keysym, NULL);
   2547              if (len)
   2548              {
   2549                  WCHAR wch;
   2550                  if (ntdll_umbstowcs( s, len, &amp;wch, 1 )) ret = wch;
   2551              }
   2552              break;
   2553          }
   2554  
   2555          default: /* reserved */
   2556              FIXME("Unknown wMapType %d !\n", wMapType);
   2557              break;
   2558      }
   2559  
   2560      pthread_mutex_unlock( &amp;kbd_mutex );
   2561      TRACE( "returning 0x%x.\n", ret );
   2562      return ret;
   2563  }
</pre>

第 2467 行用到的扫描码来自下面这个函数：

**`dlls/winex11.drv/keyboard.c`**，函数 `keyc2scan`，第 149–243 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/winex11.drv/keyboard.c#L149-L243)）。Wine 11.19 中完全相同（从第 142 行开始）。

<pre>
    149  static WORD keyc2scan( unsigned int keycode, unsigned int state )
    150  {
    151      unsigned int key = keycode - 8;
    152  
    153      if (!use_xkb) return default_keyc2scan[keycode - min_keycode];
    154  
    155      /* base keys can be mapped directly */
    156      if (key &lt;= KEY_KPDOT) return key;
    157  
    158  #ifdef KEY_SYSRQ
    159      /* map keys found in KBDTABLES definitions (Txx Xxx Yxx macros) */
    160      switch (key)
    161      {
    162      case 84 /* ISO_Level3_Shift */: return 0x005a; /* T5A / VK_OEM_WSCTRL */
    163      case KEY_SYSRQ: return 0x0054; /* T54 / VK_SNAPSHOT */
    164      case KEY_102ND: return 0x0056; /* T56 / VK_OEM_102 */
    165      case KEY_F11: return 0x0057; /* T57 / VK_F11 */
    166      case KEY_F12: return 0x0058; /* T58 / VK_F12 */
    167      case KEY_LINEFEED: return 0x0059; /* T59 / VK_CLEAR */
    168      case KEY_EXIT: return 0x005b; /* T5B / VK_OEM_FINISH */
    169      case KEY_OPEN: return 0x005c; /* T5C / VK_OEM_JUMP */
    170      /* FIXME: map a KEY to T5D / VK_EREOF */
    171      /* FIXME: map a KEY to T5E / VK_OEM_BACKTAB */
    172      case KEY_COMPOSE: return 0x005f; /* T5F / VK_OEM_AUTO */
    173      case KEY_SCALE: return 0x0062; /* T62 / VK_ZOOM */
    174      case KEY_HELP: return 0x0063; /* T63 / VK_HELP */
    175      case KEY_F13: return 0x0064; /* T64 / VK_F13 */
    176      case KEY_F14: return 0x0065; /* T65 / VK_F14 */
    177      case KEY_F15: return 0x0066; /* T66 / VK_F15 */
    178      case KEY_F16: return 0x0067; /* T67 / VK_F16 */
    179      case KEY_F17: return 0x0068; /* T68 / VK_F17 */
    180      case KEY_F18: return 0x0069; /* T69 / VK_F18 */
    181      case KEY_F19: return 0x006a; /* T6A / VK_F19 */
    182      case KEY_F20: return 0x006b; /* T6B / VK_F20 */
    183      case KEY_F21: return 0x006c; /* T6C / VK_F21 */
    184      case KEY_F22: return 0x006d; /* T6D / VK_F22 */
    185      case KEY_F23: return 0x006e; /* T6E / VK_F23 */
    186      /* FIXME: map a KEY to T6F / VK_OEM_PA3 */
    187      case KEY_COMPUTER: return 0x0071; /* T71 / VK_OEM_RESET */
    188      /* FIXME: map a KEY to T73 / VK_ABNT_C1 */
    189      case KEY_F24: return 0x0076; /* T76 / VK_F24 */
    190      case KEY_KPPLUSMINUS: return 0x007b; /* T7B / VK_OEM_PA1 */
    191      /* FIXME: map a KEY to T7C / VK_TAB */
    192      /* FIXME: map a KEY to T7E / VK_ABNT_C2 */
    193      /* FIXME: map a KEY to T7F / VK_OEM_PA2 */
    194      case KEY_PREVIOUSSONG: return 0x0110; /* X10 / VK_MEDIA_PREV_TRACK */
    195      case KEY_NEXTSONG: return 0x0119; /* X19 / VK_MEDIA_NEXT_TRACK */
    196      case KEY_KPENTER: return 0x011c; /* X1C / VK_RETURN */
    197      case KEY_RIGHTCTRL: return 0x011d; /* X1D / VK_RCONTROL */
    198      case KEY_MUTE: return 0x0120; /* X20 / VK_VOLUME_MUTE */
    199      case KEY_PROG2: return 0x0121; /* X21 / VK_LAUNCH_APP2 */
    200      case KEY_PLAYPAUSE: return 0x0122; /* X22 / VK_MEDIA_PLAY_PAUSE */
    201      case KEY_STOPCD: return 0x0124; /* X24 / VK_MEDIA_STOP */
    202      case KEY_VOLUMEDOWN: return 0x012e; /* X2E / VK_VOLUME_DOWN */
    203      case KEY_VOLUMEUP: return 0x0130; /* X30 / VK_VOLUME_UP */
    204      case KEY_HOMEPAGE: return 0x0132; /* X32 / VK_BROWSER_HOME */
    205      case KEY_KPSLASH: return 0x0135; /* X35 / VK_DIVIDE */
    206      case KEY_PRINT: return 0x0137; /* X37 / VK_SNAPSHOT */
    207      case KEY_RIGHTALT: return 0x0138; /* X38 / VK_RMENU */
    208      case KEY_CANCEL: return 0x0146; /* X46 / VK_CANCEL */
    209      case KEY_HOME: return 0x0147; /* X47 / VK_HOME */
    210      case KEY_UP: return 0x0148; /* X48 / VK_UP */
    211      case KEY_PAGEUP: return 0x0149; /* X49 / VK_PRIOR */
    212      case KEY_LEFT: return 0x014b; /* X4B / VK_LEFT */
    213      case KEY_RIGHT: return 0x014d; /* X4D / VK_RIGHT */
    214      case KEY_END: return 0x014f; /* X4F / VK_END */
    215      case KEY_DOWN: return 0x0150; /* X50 / VK_DOWN */
    216      case KEY_PAGEDOWN: return 0x0151; /* X51 / VK_NEXT */
    217      case KEY_INSERT: return 0x0152; /* X52 / VK_INSERT */
    218      case KEY_DELETE: return 0x0153; /* X53 / VK_DELETE */
    219      case KEY_LEFTMETA: return 0x015b; /* X5B / VK_LWIN */
    220      case KEY_RIGHTMETA: return 0x015c; /* X5C / VK_RWIN */
    221      case KEY_MENU: return 0x015d; /* X5D / VK_APPS */
    222      case KEY_POWER: return 0x015e; /* X5E / VK_POWER */
    223      case KEY_SLEEP: return 0x015f; /* X5F / VK_SLEEP */
    224      case KEY_FIND: return 0x0165; /* X65 / VK_BROWSER_SEARCH */
    225      case KEY_BOOKMARKS: return 0x0166; /* X66 / VK_BROWSER_FAVORITES */
    226      case KEY_REFRESH: return 0x0167; /* X67 / VK_BROWSER_REFRESH */
    227      case KEY_STOP: return 0x0168; /* X68 / VK_BROWSER_STOP */
    228      case KEY_FORWARD: return 0x0169; /* X69 / VK_BROWSER_FORWARD */
    229      case KEY_BACK: return 0x016a; /* X6A / VK_BROWSER_BACK */
    230      case KEY_PROG1: return 0x016b; /* X6B / VK_LAUNCH_APP1 */
    231      case KEY_MAIL: return 0x016c; /* X6C / VK_LAUNCH_MAIL */
    232      case KEY_MEDIA: return 0x016d; /* X6D / VK_LAUNCH_MEDIA_SELECT */
    233      case KEY_PAUSE:
    234          if (state &amp; ControlMask) return 0x0146; /* X46 / VK_CANCEL */
    235          return 0x021d; /* Y1D / VK_PAUSE */
    236      }
    237  #else
    238      FIXME( "evdev keycodes not available, scancode mapping is going to be broken\n" );
    239  #endif
    240  
<b>►   241      /* otherwise just make up some extended scancode */</b>
<b>►   242      return 0x200 | (key &amp; 0x7f);</b>
    243  }
</pre>

## 2. 触发条件

都要求使用 X11 显示驱动。键盘布局是美式（`00000409`）。

### 触发条件 1：扫描码转虚拟键（`MAPVK_VSC_TO_VK`），小键盘的 `+`、`-`、`*`

| 扫描码 | Windows | Wine |
|---|---|---|
| `0x4a`（小键盘 `-`） | `0x6d` `VK_SUBTRACT` | **0** |
| `0x4e`（小键盘 `+`） | `0x6b` `VK_ADD` | **0** |
| `0x37`（小键盘 `*`） | `0x6a` `VK_MULTIPLY` | **`0x2c`** `VK_SNAPSHOT`（截屏键） |

### 触发条件 2：虚拟键转扫描码（`MAPVK_VK_TO_VSC`），小键盘的数字和小数点

| 虚拟键 | Windows | Wine |
|---|---|---|
| `VK_NUMPAD0` 到 `VK_NUMPAD9` | `0x52`、`0x4f` … `0x49` | **全部是 0** |
| `VK_DECIMAL` | `0x53` | `0x79` |

### 触发条件 3：键盘上没有的键

| 虚拟键 | Windows | Wine |
|---|---|---|
| `0x19`（`VK_KANJI`） | 0 | `0x7b` |
| `0x15`（`VK_KANA`） | 0 | `0x7a` |
| `0x03`（`VK_CANCEL`） | `0x46` | `0x68` |

F13–F24 等也不同。**关闭 X11 驱动后，381 个转换全部和 Windows 相同。**

## 3. 原因

- **触发条件 1**：循环找到小键盘的键之后故意不停（第 2470–2473 行），想看看后面有没有更合适的键。可是后面任何一个扫描码低 8 位相同的键都会覆盖结果，即使那个键没有虚拟键（值为 0）。第 2467 行又去掉了高位，所以 `0x137`（截屏键）和编造的 `0x24a` 都会被当成同一个扫描码。
- **触发条件 2**：驱动的表里，小键盘的数字键记录为 `VK_INSERT`、`VK_END` 等，没有 `VK_NUMPAD0`–`9`，所以找不到。`win32u` 的通用实现有一步"数字 → 对应的功能键"转换，X11 驱动没有。
- **触发条件 3**：X11 键盘上不属于标准键盘的键，`keyc2scan` 会编一个扫描码（第 242 行，`0x200` 加编号）。`MapVirtualKeyEx` 去掉高位后，把它当成真的扫描码返回。

## 4. 修复方案

- 触发条件 1：继续寻找时，不要用 0 覆盖已经找到的结果；比较扫描码时区分普通键和扩展键（`0x1xx`），并跳过编造的扫描码。
- 触发条件 2：查找之前，像通用实现那样把 `VK_NUMPAD0`–`9` 和 `VK_DECIMAL` 换成对应的功能键。
- 触发条件 3：结果是编造的扫描码时返回 0。
- 或者像 [11](11_GetKeyNameText.md) 一样，交给 `win32u` 的通用实现。改动更大，要在非美式键盘上测试。
- 注意 `dlls/user32/tests/input.c` 的 `test_key_map`：它要求 `VK_NUMPAD4` 和 `VK_LEFT` 的扫描码相同时，反向转换得到 `VK_LEFT`。现在 Wine 对小键盘数字返回 0，这部分检查被跳过了。

## 5. 相关的 Wine bug 报告

- [60476](https://bugs.winehq.org/show_bug.cgi?id=60476)（未确认）：日文键盘上的专用键得到编造的扫描码。和触发条件 3 来自同一行代码（第 242 行），但那份报告只讲日文键盘。
- 触发条件 1 和 2 没有找到相同的报告。
