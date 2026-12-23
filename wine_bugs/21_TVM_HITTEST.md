# TreeView 文字右边 4 个像素没有算作点中文字

| | |
|---|---|
| 建议的英文标题 | comctl32/treeview: TVM_HITTEST label area is 4 pixels narrower than the rectangle from TVM_GETITEMRECT |
| 组件 | comctl32 |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/comctl32/treeview.c`**，函数 `TREEVIEW_HitTest`，第 3795–3872 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/treeview.c#L3795-L3872)）。Wine 11.19 中完全相同（从第 3795 行开始）。

<pre>
   3795  static TREEVIEW_ITEM *
   3796  TREEVIEW_HitTest(const TREEVIEW_INFO *infoPtr, LPTVHITTESTINFO lpht)
   3797  {
   3798      TREEVIEW_ITEM *item;
   3799      RECT rect;
   3800      UINT status;
   3801      LONG x, y;
   3802  
   3803      lpht-&gt;hItem = 0;
   3804      GetClientRect(infoPtr-&gt;hwnd, &amp;rect);
   3805      status = 0;
   3806      x = lpht-&gt;pt.x;
   3807      y = lpht-&gt;pt.y;
   3808  
   3809      if (x &lt; rect.left)
   3810      {
   3811          status |= TVHT_TOLEFT;
   3812      }
   3813      else if (x &gt; rect.right)
   3814      {
   3815          status |= TVHT_TORIGHT;
   3816      }
   3817  
   3818      if (y &lt; rect.top)
   3819      {
   3820          status |= TVHT_ABOVE;
   3821      }
   3822      else if (y &gt; rect.bottom)
   3823      {
   3824          status |= TVHT_BELOW;
   3825      }
   3826  
   3827      if (status)
   3828      {
   3829          lpht-&gt;flags = status;
   3830          return NULL;
   3831      }
   3832  
   3833      item = TREEVIEW_HitTestPoint(infoPtr, lpht-&gt;pt);
   3834      if (!item)
   3835      {
   3836          lpht-&gt;flags = TVHT_NOWHERE;
   3837          return NULL;
   3838      }
   3839  
   3840      if (!item-&gt;textWidth)
   3841          TREEVIEW_ComputeTextWidth(infoPtr, item, 0);
   3842  
<b>►  3843      if (x &gt;= item-&gt;textOffset + item-&gt;textWidth)</b>
<b>►  3844      {</b>
<b>►  3845          lpht-&gt;flags = TVHT_ONITEMRIGHT;</b>
<b>►  3846      }</b>
   3847      else if (x &gt;= item-&gt;textOffset)
   3848      {
   3849          lpht-&gt;flags = TVHT_ONITEMLABEL;
   3850      }
   3851      else if (x &gt;= item-&gt;imageOffset)
   3852      {
   3853          lpht-&gt;flags = TVHT_ONITEMICON;
   3854      }
   3855      else if (x &gt;= item-&gt;stateOffset)
   3856      {
   3857          lpht-&gt;flags = TVHT_ONITEMSTATEICON;
   3858      }
   3859      else if (x &gt;= item-&gt;linesOffset &amp;&amp; infoPtr-&gt;dwStyle &amp; TVS_HASBUTTONS)
   3860      {
   3861          lpht-&gt;flags = TVHT_ONITEMBUTTON;
   3862      }
   3863      else
   3864      {
   3865          lpht-&gt;flags = TVHT_ONITEMINDENT;
   3866      }
   3867  
   3868      lpht-&gt;hItem = item;
   3869      TRACE("(%ld, %ld) : result 0x%x\n", lpht-&gt;pt.x, lpht-&gt;pt.y, lpht-&gt;flags);
   3870  
   3871      return item;
   3872  }
</pre>

返回文字矩形的函数，右边多加了 4：

**`dlls/comctl32/treeview.c`**，函数 `TREEVIEW_GetItemRect`，第 2089–2129 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/treeview.c#L2089-L2129)）。Wine 11.19 中完全相同（从第 2089 行开始）。

<pre>
   2089  static LRESULT
   2090  TREEVIEW_GetItemRect(const TREEVIEW_INFO *infoPtr, BOOL fTextRect, LPRECT lpRect)
   2091  {
   2092      TREEVIEW_ITEM *item;
   2093      const HTREEITEM *pItem = (HTREEITEM *)lpRect;
   2094  
   2095      TRACE("\n");
   2096  
   2097      if (pItem == NULL)
   2098          return FALSE;
   2099  
   2100      item = *pItem;
   2101      if (!TREEVIEW_ValidItem(infoPtr, item) || !ISVISIBLE(item))
   2102          return FALSE;
   2103  
   2104      /*
   2105       * If wParam is TRUE return the text size otherwise return
   2106       * the whole item size
   2107       */
   2108      if (fTextRect)
   2109      {
   2110          /* Windows does not send TVN_GETDISPINFO here. */
   2111  
   2112          lpRect-&gt;top = item-&gt;rect.top;
   2113          lpRect-&gt;bottom = item-&gt;rect.bottom;
   2114  
   2115          lpRect-&gt;left = item-&gt;textOffset;
   2116          if (!item-&gt;textWidth)
   2117                  TREEVIEW_ComputeTextWidth(infoPtr, item, 0);
   2118  
<b>►  2119          lpRect-&gt;right = item-&gt;textOffset + item-&gt;textWidth + 4;</b>
   2120      }
   2121      else
   2122      {
   2123          *lpRect = item-&gt;rect;
   2124      }
   2125  
   2126      TRACE("%s [%s]\n", fTextRect ? "text" : "item", wine_dbgstr_rect(lpRect));
   2127  
   2128      return TRUE;
   2129  }
</pre>

## 2. 触发条件

### 触发条件 1：点在文字矩形最右边 4 个像素内

先用 `TVM_GETITEMRECT`（参数为 `TRUE`）取文字矩形，再用 `TVM_HITTEST` 测试。

| 离矩形右边的距离 | Windows | Wine |
|---|---|---|
| 5 像素及更多 | `TVHT_ONITEMLABEL` | `TVHT_ONITEMLABEL`（一致） |
| 1–4 像素 | `TVHT_ONITEMLABEL` | **`TVHT_ONITEMRIGHT`** |
| 正好在右边界上 | `TVHT_ONITEMLABEL` | **`TVHT_ONITEMRIGHT`** |

### 触发条件 2：文字为空的节点

文字宽度是 0，矩形只剩多加的 4 个像素。Windows 上这 4 个像素都算点中文字；Wine 上全都不算，所以这个节点的文字**点不中**。

v5 和 v6 控件的结果相同。Explorer++ 的 `TreeViewTest.ItemPosition`、`MiddleClick` 因此失败。

## 3. 原因

两处代码对"文字有多宽"的算法不同：返回矩形时加 4（第 2119 行），命中测试时不加（第 3843 行）。

## 4. 修复方案

- 命中测试用和 `TVM_GETITEMRECT` 相同的宽度。
- 最好把这 4 个像素定义成一个常量，两处共用。
- Windows 上右边界那一个像素也算点中，写比较条件时要注意。
- 建议在 `dlls/comctl32/tests/treeview.c` 的 `test_TVM_HITTEST` 里加右边的检查。现在只测了左边。

## 5. 相关的 Wine bug 报告

没有找到相同的报告（搜索过 `TVM_HITTEST`、`treeview`）。
