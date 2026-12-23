# 新版 TreeView 左边少了 3 个像素的空白

| | |
|---|---|
| 建议的英文标题 | comctl32/treeview: Version 6 is missing the 3 pixel left margin of items |
| 组件 | comctl32 |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/comctl32/treeview.c`**，函数 `TREEVIEW_ComputeItemInternalMetrics`，第 913–926 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/treeview.c#L913-L926)）。Wine 11.19 中完全相同（从第 913 行开始）。

<pre>
    913  static VOID
    914  TREEVIEW_ComputeItemInternalMetrics(const TREEVIEW_INFO *infoPtr, TREEVIEW_ITEM *item)
    915  {
    916      /* has TVS_LINESATROOT and (TVS_HASLINES|TVS_HASBUTTONS) */
    917      BOOL lar = ((infoPtr-&gt;dwStyle &amp; (TVS_LINESATROOT|TVS_HASLINES|TVS_HASBUTTONS))
    918                  &gt; TVS_LINESATROOT);
    919  
<b>►   920      item-&gt;linesOffset = infoPtr-&gt;uIndent * (lar ? item-&gt;iLevel : item-&gt;iLevel - 1)</b>
<b>►   921          - infoPtr-&gt;scrollX;</b>
<b>►   922      item-&gt;stateOffset = item-&gt;linesOffset + infoPtr-&gt;uIndent;</b>
<b>►   923      item-&gt;imageOffset = item-&gt;stateOffset</b>
<b>►   924          + (STATEIMAGEINDEX(item-&gt;state) ? infoPtr-&gt;stateImageWidth : 0);</b>
<b>►   925      item-&gt;textOffset  = item-&gt;imageOffset + infoPtr-&gt;normalImageWidth;</b>
    926  }
</pre>

## 2. 触发条件

### 触发条件：v6 控件，任何样式

表中是根节点文字矩形的左边位置（像素）。

| 样式 | Windows v6 | Wine |
|---|---|---|
| 没有样式、`TVS_HASBUTTONS`、`TVS_HASLINES` 或 `TVS_LINESATROOT` | 3 | 0 |
| `TVS_HASLINES` 加 `TVS_LINESATROOT` | 22 | 19 |

Windows 的 v5 控件没有这 3 个像素，和 Wine 相同（只测了没有样式的情况）。点在这 3 个像素上，Windows 返回 `TVHT_ONITEMINDENT`。
有图标列表时，Windows 比 Wine 多 6 个像素：其中 3 个来自这里，另外 3 个的来源没有查。

影响：布局和 Windows 略有不同。Explorer++ 的 `TreeViewTest.ItemPosition` 在修好 [21](21_TVM_HITTEST.md) 以后，会因为这个原因继续失败。

## 3. 原因

第 920–925 行从 0 开始计算连线、图标和文字的位置，没有左边距。Windows 从 v6 开始加了 3 个像素，Wine 没有区分版本。

## 4. 修复方案

- v6 控件计算起点时加 3 个像素；v5 不变。
- 后面的位置都由起点推出，会一起移动。命中测试、绘制和横向滚动的范围要一起核对。
- 有图标列表时多出的另外 3 个像素，要单独弄清楚再改。

## 5. 相关的 Wine bug 报告

- [47028](https://bugs.winehq.org/show_bug.cgi?id=47028)（新报告，未修复）：**可能是同一个原因，没有验证。** WinSCP 左边的主机列表在 Windows 上"边框和图标之间有空白"，Wine 没有。
