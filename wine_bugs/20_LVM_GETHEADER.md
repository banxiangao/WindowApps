# 新版 ListView 创建时不可见，就没有表头

| | |
|---|---|
| 建议的英文标题 | comctl32/listview: Version 6 doesn't create the header when the control is created without WS_VISIBLE |
| 组件 | comctl32 |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

> Wine 开发者已经知道这个差异：`dlls/comctl32/tests/listview.c` 的 `test_create` 有 7 处用 `todo_wine_if(is_version_6)` 标出。上报时请说明这一点，并给出受影响的程序。

## 1. 源码

**`dlls/comctl32/listview.c`**，函数 `LISTVIEW_Create`，第 9657–9700 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/listview.c#L9657-L9700)）。Wine 11.19 中完全相同（从第 9657 行开始）。

<pre>
   9657  static LRESULT LISTVIEW_Create(HWND hwnd, const CREATESTRUCTW *lpcs)
   9658  {
   9659    LISTVIEW_INFO *infoPtr = (LISTVIEW_INFO *)GetWindowLongPtrW(hwnd, 0);
   9660  
   9661    TRACE("lpcs %p, style %#lx\n", lpcs, lpcs-&gt;style);
   9662  
   9663    infoPtr-&gt;dwStyle = lpcs-&gt;style;
   9664    map_style_view(infoPtr);
   9665  
   9666    infoPtr-&gt;notifyFormat = SendMessageW(infoPtr-&gt;hwndNotify, WM_NOTIFYFORMAT,
   9667                                         (WPARAM)infoPtr-&gt;hwndSelf, NF_QUERY);
   9668    /* on error defaulting to ANSI notifications */
   9669    if (infoPtr-&gt;notifyFormat == 0) infoPtr-&gt;notifyFormat = NFR_ANSI;
   9670    TRACE("notify format=%d\n", infoPtr-&gt;notifyFormat);
   9671  
<b>►  9672    if ((infoPtr-&gt;uView == LV_VIEW_DETAILS) &amp;&amp; (lpcs-&gt;style &amp; WS_VISIBLE))</b>
<b>►  9673    {</b>
<b>►  9674      if (LISTVIEW_CreateHeader(infoPtr) &lt; 0)  return -1;</b>
<b>►  9675    }</b>
<b>►  9676    else</b>
<b>►  9677      infoPtr-&gt;hwndHeader = 0;</b>
   9678  
   9679    /* init item size to avoid division by 0 */
   9680    LISTVIEW_UpdateItemSize (infoPtr);
   9681    LISTVIEW_UpdateSize (infoPtr);
   9682  
   9683    if (infoPtr-&gt;uView == LV_VIEW_DETAILS)
   9684    {
   9685      if (!(LVS_NOCOLUMNHEADER &amp; lpcs-&gt;style) &amp;&amp; (WS_VISIBLE &amp; lpcs-&gt;style))
   9686      {
   9687        ShowWindow(infoPtr-&gt;hwndHeader, SW_SHOWNORMAL);
   9688      }
   9689      LISTVIEW_UpdateScroll(infoPtr);
   9690      /* send WM_MEASUREITEM notification */
   9691      if (infoPtr-&gt;dwStyle &amp; LVS_OWNERDRAWFIXED) notify_measureitem(infoPtr);
   9692    }
   9693  
   9694    COMCTL32_OpenThemeForWindow(hwnd, L"ListView");
   9695  
   9696    /* initialize the icon sizes */
   9697    set_icon_size(&amp;infoPtr-&gt;iconSize, infoPtr-&gt;himlNormal, infoPtr-&gt;uView != LV_VIEW_ICON);
   9698    set_icon_size(&amp;infoPtr-&gt;iconStateSize, infoPtr-&gt;himlState, TRUE);
   9699    return 0;
   9700  }
</pre>

## 2. 触发条件

### 触发条件：v6 控件、详细视图、创建时没有 `WS_VISIBLE`

表中是 `LVM_GETHEADER` 的结果。

| 时间 | Windows v6 | Windows v5 | Wine（v5 和 v6） |
|---|---|---|---|
| 刚创建完 | **有表头** | 没有 | 没有 |
| 插入一列之后 | 有 | 有 | 有（一致） |

创建时可见的控件，两边都有表头。程序如果在插入列之前就使用表头，会得到空句柄。Explorer++ 有 29 个测试因此失败。

## 3. 原因

第 9672 行只在创建时带 `WS_VISIBLE` 才建立表头。这是旧版（v5）的规则，Wine 对 v6 也这样做。

## 4. 修复方案

- v6 控件在详细视图下总是建立表头，不看 `WS_VISIBLE`；v5 保持不变。
- 控件代码要能知道自己是哪个版本。
- 表头是否显示（第 9685 行）仍按原来的条件决定。
- 修好后去掉测试里的 7 处标记。

## 5. 相关的 Wine bug 报告

没有找到相同的报告（搜索过 `LVM_GETHEADER`、`listview header`）。
