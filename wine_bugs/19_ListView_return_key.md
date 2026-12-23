# ListView 没有焦点项时，按回车不发通知

| | |
|---|---|
| 建议的英文标题 | comctl32/listview: NM_RETURN and LVN_ITEMACTIVATE are not sent when no item has the focus |
| 组件 | comctl32 |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/comctl32/listview.c`**，函数 `LISTVIEW_KeyDown`，第 10073–10177 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/listview.c#L10073-L10177)）。Wine 11.19 中完全相同（从第 10073 行开始）。

<pre>
  10073  static LRESULT LISTVIEW_KeyDown(LISTVIEW_INFO *infoPtr, INT nVirtualKey, LONG lKeyData)
  10074  {
  10075    HWND hwndSelf = infoPtr-&gt;hwndSelf;
  10076    INT nItem = -1;
  10077    NMLVKEYDOWN nmKeyDown;
  10078  
  10079    TRACE("(nVirtualKey=%d, lKeyData=%ld)\n", nVirtualKey, lKeyData);
  10080  
  10081    /* send LVN_KEYDOWN notification */
  10082    nmKeyDown.wVKey = nVirtualKey;
  10083    nmKeyDown.flags = 0;
  10084    notify_hdr(infoPtr, LVN_KEYDOWN, &amp;nmKeyDown.hdr);
  10085    if (!IsWindow(hwndSelf))
  10086      return 0;
  10087  
  10088    switch (nVirtualKey)
  10089    {
  10090    case VK_SPACE:
  10091      nItem = infoPtr-&gt;nFocusedItem;
  10092      if (infoPtr-&gt;dwLvExStyle &amp; LVS_EX_CHECKBOXES)
  10093          toggle_checkbox_state(infoPtr, infoPtr-&gt;nFocusedItem);
  10094      break;
  10095  
<b>► 10096    case VK_RETURN:</b>
<b>► 10097      if ((infoPtr-&gt;nItemCount &gt; 0) &amp;&amp; (infoPtr-&gt;nFocusedItem != -1))</b>
<b>► 10098      {</b>
<b>► 10099          if (!notify(infoPtr, NM_RETURN)) return 0;</b>
<b>► 10100          if (!notify(infoPtr, LVN_ITEMACTIVATE)) return 0;</b>
<b>► 10101      }</b>
<b>► 10102      break;</b>
  10103  
  10104    case VK_HOME:
  10105      if (infoPtr-&gt;nItemCount &gt; 0)
  10106        nItem = 0;
  10107      break;
  10108  
  10109    case VK_END:
  10110      if (infoPtr-&gt;nItemCount &gt; 0)
  10111        nItem = infoPtr-&gt;nItemCount - 1;
  10112      break;
  10113  
  10114    case VK_LEFT:
  10115      nItem = LISTVIEW_GetNextItem(infoPtr, infoPtr-&gt;nFocusedItem, LVNI_TOLEFT);
  10116      break;
  10117  
  10118    case VK_UP:
  10119      nItem = LISTVIEW_GetNextItem(infoPtr, infoPtr-&gt;nFocusedItem, LVNI_ABOVE);
  10120      break;
  10121  
  10122    case VK_RIGHT:
  10123      nItem = LISTVIEW_GetNextItem(infoPtr, infoPtr-&gt;nFocusedItem, LVNI_TORIGHT);
  10124      break;
  10125  
  10126    case VK_DOWN:
  10127      nItem = LISTVIEW_GetNextItem(infoPtr, infoPtr-&gt;nFocusedItem, LVNI_BELOW);
  10128      break;
  10129  
  10130    case VK_PRIOR:
  10131      if (infoPtr-&gt;uView == LV_VIEW_DETAILS)
  10132      {
  10133        INT topidx = LISTVIEW_GetTopIndex(infoPtr);
  10134        if (infoPtr-&gt;nFocusedItem == topidx)
  10135          nItem = topidx - LISTVIEW_GetCountPerColumn(infoPtr) + 1;
  10136        else
  10137          nItem = topidx;
  10138      }
  10139      else
  10140        nItem = infoPtr-&gt;nFocusedItem - LISTVIEW_GetCountPerColumn(infoPtr)
  10141                                      * LISTVIEW_GetCountPerRow(infoPtr);
  10142      if(nItem &lt; 0) nItem = 0;
  10143      break;
  10144  
  10145    case VK_NEXT:
  10146      if (infoPtr-&gt;uView == LV_VIEW_DETAILS)
  10147      {
  10148        INT topidx = LISTVIEW_GetTopIndex(infoPtr);
  10149        INT cnt = LISTVIEW_GetCountPerColumn(infoPtr);
  10150        if (infoPtr-&gt;nFocusedItem == topidx + cnt - 1)
  10151          nItem = infoPtr-&gt;nFocusedItem + cnt - 1;
  10152        else
  10153          nItem = topidx + cnt - 1;
  10154      }
  10155      else
  10156        nItem = infoPtr-&gt;nFocusedItem + LISTVIEW_GetCountPerColumn(infoPtr)
  10157                                      * LISTVIEW_GetCountPerRow(infoPtr);
  10158      if(nItem &gt;= infoPtr-&gt;nItemCount) nItem = infoPtr-&gt;nItemCount - 1;
  10159      break;
  10160    }
  10161  
  10162    if ((nItem != -1) &amp;&amp; (nItem != infoPtr-&gt;nFocusedItem || nVirtualKey == VK_SPACE))
  10163    {
  10164        DWORD keys = 0;
  10165  
  10166        if (GetKeyState(VK_SHIFT) &amp; 0x8000)
  10167            keys |= SHIFT_KEY;
  10168        if (GetKeyState(VK_CONTROL) &amp; 0x8000)
  10169            keys |= CTRL_KEY;
  10170        if (nVirtualKey == VK_SPACE)
  10171            keys |= SPACE_KEY;
  10172  
  10173        LISTVIEW_KeySelection(infoPtr, nItem, keys);
  10174    }
  10175  
  10176    return 0;
  10177  }
</pre>

## 2. 触发条件

列表里有内容，但没有任何一项有焦点，这时收到 `VK_RETURN`。列表视图、图标视图和详细视图都测了，v5 和 v6 控件的结果也相同。

### 触发条件 1：没有选中任何一项

| | Windows | Wine |
|---|---|---|
| 父窗口收到的通知 | `NM_RETURN`、`LVN_ITEMACTIVATE` | **都没有** |

### 触发条件 2：有一项被选中，但它没有焦点

| | Windows | Wine |
|---|---|---|
| 父窗口收到的通知 | `NM_RETURN`、`LVN_ITEMACTIVATE` | **都没有** |

程序用代码选中一项（只设 `LVIS_SELECTED`）时就是这种情况，之后按回车打不开它。
两边一致的例子：列表为空时都不发；有焦点项时都发。Explorer++ 的 `ListViewKeyPressTest.Enter` 因此失败。

## 3. 原因

第 10097 行要求"列表不为空"**并且**"有焦点项"。Windows 只要求前者。

## 4. 修复方案

- 去掉"有焦点项"这个条件，保留"列表不为空"。
- 两个通知的先后顺序，以及"返回后窗口可能已经不存在"的处理保持不变。
- 建议在 `dlls/comctl32/tests/listview.c` 加这两种情况。现有测试只测了编辑框里的回车。

## 5. 相关的 Wine bug 报告

没有找到相同的报告（搜索过 `NM_RETURN`、`LVN_ITEMACTIVATE`、`listview enter`）。
