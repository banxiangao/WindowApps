# GetKeyNameText 返回 X11 的键名，或者返回空

| | |
|---|---|
| 建议的英文标题 | winex11: GetKeyNameText() returns X11 keysym names ("Return", "KP_Add") or nothing instead of the Windows key names |
| 组件 | winex11.drv |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/winex11.drv/keyboard.c`**，函数 `X11DRV_GetKeyNameText`，第 2568–2681 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/winex11.drv/keyboard.c#L2568-L2681)）。Wine 11.19 中完全相同（从第 2559 行开始）。

<pre>
   2568  INT X11DRV_GetKeyNameText( LONG lParam, LPWSTR lpBuffer, INT nSize )
   2569  {
   2570    Display *display = thread_init_display();
   2571    int vkey, ansi, scanCode;
   2572    KeyCode keyc;
   2573    int keyi;
   2574    KeySym keys;
   2575    char *name;
   2576  
   2577    scanCode = lParam &gt;&gt; 16;
   2578    scanCode &amp;= 0x1ff;  /* keep "extended-key" flag with code */
   2579    if (scanCode == 0x145) return -1; /* use default implementation for VK_PAUSE */
   2580  
   2581    vkey = X11DRV_MapVirtualKeyEx( scanCode, MAPVK_VSC_TO_VK_EX, NtUserGetKeyboardLayout(0) );
   2582  
   2583    /*  handle "don't care" bit (0x02000000) */
   2584    if (!(lParam &amp; 0x02000000)) {
   2585      switch (vkey) {
   2586           case VK_RSHIFT:
   2587           case VK_LSHIFT:
   2588                            vkey = VK_SHIFT;
   2589                            break;
   2590         case VK_LCONTROL:
   2591         case VK_RCONTROL:
   2592                            vkey = VK_CONTROL;
   2593                            break;
   2594            case VK_LMENU:
   2595            case VK_RMENU:
   2596                            vkey = VK_MENU;
   2597                            break;
   2598      }
   2599    }
   2600  
   2601    ansi = X11DRV_MapVirtualKeyEx( vkey, MAPVK_VK_TO_CHAR, NtUserGetKeyboardLayout(0) );
   2602    TRACE("scan 0x%04x, vkey 0x%04X, ANSI 0x%04x\n", scanCode, vkey, ansi);
   2603  
   2604    /* first get the name of the "regular" keys which is the Upper case
   2605       value of the keycap imprint.                                     */
   2606    if ( ((ansi &gt;= 0x21) &amp;&amp; (ansi &lt;= 0x7e)) &amp;&amp;
   2607         (scanCode != 0x137) &amp;&amp;   /* PrtScn   */
   2608         (scanCode != 0x135) &amp;&amp;   /* numpad / */
   2609         (scanCode != 0x37 ) &amp;&amp;   /* numpad * */
   2610         (scanCode != 0x4a ) &amp;&amp;   /* numpad - */
   2611         (scanCode != 0x4e ) )    /* numpad + */
   2612        {
   2613          if (nSize &gt;= 2)
   2614          {
   2615            *lpBuffer = RtlUpcaseUnicodeChar( ansi );
   2616            *(lpBuffer+1) = 0;
   2617            return 1;
   2618          }
   2619       else
   2620          return 0;
   2621    }
   2622  
   2623    /* FIXME: horrible hack to fix function keys. Windows reports scancode
   2624              without "extended-key" flag. However Wine generates scancode
   2625              *with* "extended-key" flag. Seems to occur *only* for the
   2626              function keys. Soooo.. We will leave the table alone and
   2627              fudge the lookup here till the other part is found and fixed!!! */
   2628  
   2629    if ( ((scanCode &gt;= 0x13b) &amp;&amp; (scanCode &lt;= 0x144)) ||
   2630         (scanCode == 0x157) || (scanCode == 0x158))
   2631      scanCode &amp;= 0xff;   /* remove "extended-key" flag for Fx keys */
   2632  
   2633    /* let's do scancode -&gt; keycode -&gt; keysym -&gt; String */
   2634  
   2635    pthread_mutex_lock( &amp;kbd_mutex );
   2636  
   2637    for (keyi=min_keycode; keyi&lt;=max_keycode; keyi++)
   2638        if (keyc2scan( keyi, 0 ) == scanCode)
   2639           break;
   2640    if (keyi &lt;= max_keycode)
   2641    {
   2642        INT rc;
   2643  
   2644        keyc = (KeyCode) keyi;
   2645        keys = XkbKeycodeToKeysym( display, keyc, 0, 0 );
<b>►  2646        name = XKeysymToString(keys);</b>
   2647  
   2648        if (name &amp;&amp; (vkey == VK_SHIFT || vkey == VK_CONTROL || vkey == VK_MENU))
   2649        {
   2650            char* idx = strrchr(name, '_');
   2651            if (idx &amp;&amp; (idx[1] == 'r' || idx[1] == 'R' || idx[1] == 'l' || idx[1] == 'L') &amp;&amp; !idx[2])
   2652            {
   2653                pthread_mutex_unlock( &amp;kbd_mutex );
   2654                TRACE("found scan=%04x keyc=%u keysym=%lx modified_string=%s\n",
   2655                      scanCode, keyc, keys, debugstr_an(name,idx-name));
<b>►  2656                rc = ntdll_umbstowcs( name, idx - name + 1, lpBuffer, nSize );</b>
   2657                if (!rc) rc = nSize;
   2658                lpBuffer[--rc] = 0;
<b>►  2659                return rc;</b>
   2660            }
   2661        }
   2662  
   2663        if (name)
   2664        {
   2665            pthread_mutex_unlock( &amp;kbd_mutex );
   2666            TRACE("found scan=%04x keyc=%u keysym=%04x vkey=%04x string=%s\n",
   2667                  scanCode, keyc, (int)keys, vkey, debugstr_a(name));
<b>►  2668            rc = ntdll_umbstowcs( name, strlen(name) + 1, lpBuffer, nSize );</b>
   2669            if (!rc) rc = nSize;
   2670            lpBuffer[--rc] = 0;
<b>►  2671            return rc;</b>
   2672        }
   2673    }
   2674  
   2675    /* Finally issue WARN for unknown keys   */
   2676  
   2677    pthread_mutex_unlock( &amp;kbd_mutex );
   2678    WARN("(%08x,%p,%d): unsupported key, vkey=%04X, ansi=%04x\n",(int)lParam,lpBuffer,nSize,vkey,ansi);
<b>►  2679    *lpBuffer = 0;</b>
<b>►  2680    return 0;</b>
   2681  }
</pre>

## 2. 触发条件

都要求使用 X11 显示驱动。键盘布局是美式（`00000409`）。

### 触发条件 1：名字和 Windows 不同的键

| 扫描码 | Windows | Wine |
|---|---|---|
| `0x01c` | `Enter` | `Return` |
| `0x001` | `Esc` | `Escape` |
| `0x01d` | `Ctrl` | `Control` |
| `0x039` | `Space` | `space` |
| `0x04a`、`0x04e` | `Num -`、`Num +` | `KP_Subtract`、`KP_Add` |
| `0x149`、`0x151` | `Page Up`、`Page Down` | `Prior`、`Next` |

程序用这些名字显示快捷键，所以界面上会出现 `Control+Return` 这样的文字。

### 触发条件 2：右边的 Shift、Ctrl、Alt

| 扫描码 | Windows | Wine |
|---|---|---|
| `0x036` | `Right Shift` | `Shift` |
| `0x11d` | `Right Ctrl` | `Control` |
| `0x138` | `Right Alt` | `Alt` |

### 触发条件 3：X11 键盘上没有对应的键

| 扫描码 | Windows | Wine |
|---|---|---|
| `0x14a` | 返回 1，`-` | 返回 **0** |
| `0x14e` | 返回 1，`+` | 返回 **0** |
| `0x139` | 返回 1，空格 | 返回 **0** |

第一轮测了 177 个扫描码，有 53 个和 Windows 不同。**关闭 X11 驱动后，两轮测试都没有任何差异。** Explorer++ 的 `AcceleratorHelperTest` 因此失败。

## 3. 原因

Wine 有两份实现。`win32u` 里的通用实现按 Windows 的键名表查找，结果是对的，但只有驱动返回 -1（"我不处理"）时才会用到它。X11 驱动几乎从不返回 -1：

- 第 2646 行直接把 X11 的键名（`XKeysymToString`）交给程序，这就是触发条件 1。
- 第 2654–2659 行去掉键名结尾的 `_L`、`_R`，所以分不出左右，这就是触发条件 2。
- 找不到键时返回 0（"没有名字"），而不是 -1（第 2679–2680 行），这就是触发条件 3。

## 4. 修复方案

- 让 X11 驱动对它不需要特殊处理的键返回 -1，交给 `win32u` 的通用实现。`0x145`（Num Lock）现在就是这样做的（第 2579 行）。
- 最彻底的办法是所有键都交给通用实现。但要先在非美式键盘上比较：通用实现依赖驱动提供的键盘表，没有时会退回美式键盘。
- 完成后，可以去掉 `dlls/user32/tests/input.c` 里 `test_keynames` 的多处 `todo_value` 标记。

## 5. 相关的 Wine bug 报告

- [41578](https://bugs.winehq.org/show_bug.cgi?id=41578)（未确认）：**很可能是同一个 bug。** XShell 保存的快捷键在 Wine 里是 `ControlShift+Y`，在 Windows 上是 `Ctrl+Shift+Y`。建议把本文的数据补充到那里。
- [10549](https://bugs.winehq.org/show_bug.cgi?id=10549)（已关闭，因为没有人继续）：标题就是 "GetKeyNameText returns different text from Windows"。关闭时写明：如果问题还在，可以重新打开。
- [16195](https://bugs.winehq.org/show_bug.cgi?id=16195)（已修复）：同一个函数的返回长度。
- Wine 自己的测试 `test_keynames` 已经用 `todo_wine` 标出 `Num *`、`Ctrl`、`Right Ctrl` 等键，所以这是已知但没有修的问题。
