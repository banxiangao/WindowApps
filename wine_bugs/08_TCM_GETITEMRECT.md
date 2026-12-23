# TCM_GETITEMRECT 对看不见的标签返回失败

| | |
|---|---|
| 建议的英文标题 | comctl32/tab: TCM_GETITEMRECT returns FALSE for existing tabs outside of the visible area |
| 组件 | comctl32 |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/comctl32/tab.c`**，函数 `TAB_InternalGetItemRect`，第 368–499 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/tab.c#L368-L499)）。Wine 11.19 中完全相同（从第 362 行开始）。

<pre>
    368  static BOOL TAB_InternalGetItemRect(
    369    const TAB_INFO* infoPtr,
    370    INT         itemIndex,
    371    RECT*       itemRect,
    372    RECT*       selectedRect)
    373  {
    374    RECT tmpItemRect,clientRect;
    375  
    376    /* Perform a sanity check and a trivial visibility check. */
    377    if ( (infoPtr-&gt;uNumItem &lt;= 0) ||
    378         (itemIndex &gt;= infoPtr-&gt;uNumItem) ||
    379         (!(((infoPtr-&gt;dwStyle &amp; TCS_MULTILINE) || (infoPtr-&gt;dwStyle &amp; TCS_VERTICAL))) &amp;&amp;
    380           (itemIndex &lt; infoPtr-&gt;leftmostVisible)))
    381      {
    382          TRACE("Not Visible\n");
    383          SetRect(itemRect, 0, 0, 0, infoPtr-&gt;tabHeight);
    384          SetRectEmpty(selectedRect);
    385          return FALSE;
    386      }
    387  
    388    /*
    389     * Avoid special cases in this procedure by assigning the "out"
    390     * parameters if the caller didn't supply them
    391     */
    392    if (itemRect == NULL)
    393      itemRect = &amp;tmpItemRect;
    394  
    395    /* Retrieve the unmodified item rect. */
    396    *itemRect = TAB_GetItem(infoPtr,itemIndex)-&gt;rect;
    397  
    398    /* calculate the times bottom and top based on the row */
    399    GetClientRect(infoPtr-&gt;hwnd, &amp;clientRect);
    400  
    401    if ((infoPtr-&gt;dwStyle &amp; TCS_BOTTOM) &amp;&amp; (infoPtr-&gt;dwStyle &amp; TCS_VERTICAL))
    402    {
    403      itemRect-&gt;right  = clientRect.right - SELECTED_TAB_OFFSET - itemRect-&gt;left * infoPtr-&gt;tabHeight -
    404                         ((infoPtr-&gt;dwStyle &amp; TCS_BUTTONS) ? itemRect-&gt;left * BUTTON_SPACINGX : 0);
    405      itemRect-&gt;left   = itemRect-&gt;right - infoPtr-&gt;tabHeight;
    406    }
    407    else if (infoPtr-&gt;dwStyle &amp; TCS_VERTICAL)
    408    {
    409      itemRect-&gt;left   = clientRect.left + SELECTED_TAB_OFFSET + itemRect-&gt;left * infoPtr-&gt;tabHeight +
    410                         ((infoPtr-&gt;dwStyle &amp; TCS_BUTTONS) ? itemRect-&gt;left * BUTTON_SPACINGX : 0);
    411      itemRect-&gt;right  = itemRect-&gt;left + infoPtr-&gt;tabHeight;
    412    }
    413    else if (infoPtr-&gt;dwStyle &amp; TCS_BOTTOM)
    414    {
    415      itemRect-&gt;bottom = clientRect.bottom - itemRect-&gt;top * infoPtr-&gt;tabHeight -
    416                         ((infoPtr-&gt;dwStyle &amp; TCS_BUTTONS) ? itemRect-&gt;top * BUTTON_SPACINGY : SELECTED_TAB_OFFSET);
    417      itemRect-&gt;top    = itemRect-&gt;bottom - infoPtr-&gt;tabHeight;
    418    }
    419    else /* not TCS_BOTTOM and not TCS_VERTICAL */
    420    {
    421      itemRect-&gt;top    = clientRect.top + itemRect-&gt;top * infoPtr-&gt;tabHeight +
    422                         ((infoPtr-&gt;dwStyle &amp; TCS_BUTTONS) ? itemRect-&gt;top * BUTTON_SPACINGY : SELECTED_TAB_OFFSET);
    423      itemRect-&gt;bottom = itemRect-&gt;top + infoPtr-&gt;tabHeight;
    424   }
    425  
    426    /*
    427     * "scroll" it to make sure the item at the very left of the
    428     * tab control is the leftmost visible tab.
    429     */
    430    if(infoPtr-&gt;dwStyle &amp; TCS_VERTICAL)
    431    {
    432      OffsetRect(itemRect,
    433               0,
    434               -TAB_GetItem(infoPtr, infoPtr-&gt;leftmostVisible)-&gt;rect.top);
    435  
    436      /*
    437       * Move the rectangle so the first item is slightly offset from
    438       * the bottom of the tab control.
    439       */
    440      OffsetRect(itemRect,
    441               0,
    442               SELECTED_TAB_OFFSET);
    443  
    444    } else
    445    {
    446      OffsetRect(itemRect,
    447               -TAB_GetItem(infoPtr, infoPtr-&gt;leftmostVisible)-&gt;rect.left,
    448               0);
    449  
    450      /*
    451       * Move the rectangle so the first item is slightly offset from
    452       * the left of the tab control.
    453       */
    454      OffsetRect(itemRect,
    455               SELECTED_TAB_OFFSET,
    456               0);
    457    }
    458    TRACE("item %d tab h=%d, rect=(%s)\n",
    459          itemIndex, infoPtr-&gt;tabHeight, wine_dbgstr_rect(itemRect));
    460  
    461    /* Now, calculate the position of the item as if it were selected. */
    462    if (selectedRect!=NULL)
    463    {
    464      *selectedRect = *itemRect;
    465  
    466      /* The rectangle of a selected item is a bit wider. */
    467      if(infoPtr-&gt;dwStyle &amp; TCS_VERTICAL)
    468        InflateRect(selectedRect, 0, SELECTED_TAB_OFFSET);
    469      else
    470        InflateRect(selectedRect, SELECTED_TAB_OFFSET, 0);
    471  
    472      /* If it also a bit higher. */
    473      if ((infoPtr-&gt;dwStyle &amp; TCS_BOTTOM) &amp;&amp; (infoPtr-&gt;dwStyle &amp; TCS_VERTICAL))
    474      {
    475        selectedRect-&gt;left   -= 2; /* the border is thicker on the right */
    476        selectedRect-&gt;right  += SELECTED_TAB_OFFSET;
    477      }
    478      else if (infoPtr-&gt;dwStyle &amp; TCS_VERTICAL)
    479      {
    480        selectedRect-&gt;left   -= SELECTED_TAB_OFFSET;
    481        selectedRect-&gt;right  += 1;
    482      }
    483      else if (infoPtr-&gt;dwStyle &amp; TCS_BOTTOM)
    484      {
    485        selectedRect-&gt;bottom += SELECTED_TAB_OFFSET;
    486      }
    487      else /* not TCS_BOTTOM and not TCS_VERTICAL */
    488      {
    489        selectedRect-&gt;top    -= SELECTED_TAB_OFFSET;
    490        selectedRect-&gt;bottom -= 1;
    491      }
    492    }
    493  
<b>►   494    /* Check for visibility */</b>
<b>►   495    if (infoPtr-&gt;dwStyle &amp; TCS_VERTICAL)</b>
<b>►   496      return (itemRect-&gt;top &lt; clientRect.bottom) &amp;&amp; (itemRect-&gt;bottom &gt; clientRect.top);</b>
<b>►   497    else</b>
<b>►   498      return (itemRect-&gt;left &lt; clientRect.right) &amp;&amp; (itemRect-&gt;right &gt; clientRect.left);</b>
    499  }
</pre>

**`dlls/comctl32/tab.c`**，函数 `TAB_GetItemRect`，第 501–506 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/tab.c#L501-L506)）。Wine 11.19 中完全相同（从第 495 行开始）。

<pre>
    501  static inline BOOL
    502  TAB_GetItemRect(const TAB_INFO *infoPtr, INT item, RECT *rect)
    503  {
    504    TRACE("(%p, %d, %p)\n", infoPtr, item, rect);
<b>►   505    return TAB_InternalGetItemRect(infoPtr, item, rect, NULL);</b>
    506  }
</pre>

## 2. 触发条件

标签存在，但不在控件的可见范围内。下面都是 4 个标签的控件，表中依次是第 0–3 个标签的返回值；控件本身是否显示不影响结果。

### 触发条件 1：控件大小为 0×0

例如刚创建、还没有排版的控件。

| 样式 | Windows | Wine |
|---|---|---|
| 默认、`TCS_BUTTONS`、`TCS_MULTILINE`、`TCS_VERTICAL` 加 `TCS_MULTILINE` | 1 1 1 1 | **0 0 0 0** |

### 触发条件 2：标签太多，放不下

| 控件宽 60 像素 | Windows | Wine |
|---|---|---|
| 默认、`TCS_BUTTONS` | 1 1 1 1 | 1 **0 0 0** |

Wine 其实已经算好了矩形，只是返回值为 0，程序会以为调用失败。Explorer++ 有 4 个测试因此失败（`TabView.cpp:1028`）。
标签不存在时，两边都返回 0（一致）。

## 3. 原因

`TAB_InternalGetItemRect` 是控件内部用的，返回值的意思是"这个标签看得见吗"（第 494–498 行），用来决定要不要画。`TCM_GETITEMRECT` 直接把这个值返回给程序（第 505 行）。微软文档规定：成功返回 `TRUE`，和是否可见无关。

## 4. 修复方案

- 内部函数不动，因为绘制代码依赖它的返回值。
- 对外的消息处理单独决定返回值：标签存在就返回 `TRUE`，不存在就返回 `FALSE`。
- 建议在 `dlls/comctl32/tests/tab.c` 里检查返回值。现有测试只检查矩形，没有检查返回值。

## 5. 相关的 Wine bug 报告

没有找到（搜索过 `TCM_`、`tab control`）。
