# TVM_SETINSERTMARK 传 NULL 时不能取消插入标记

| | |
|---|---|
| 建议的英文标题 | comctl32/treeview: TVM_SETINSERTMARK with a NULL item doesn't remove the insertion mark |
| 组件 | comctl32 |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/comctl32/treeview.c`**，函数 `TREEVIEW_SetInsertMark`，第 2068–2082 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/treeview.c#L2068-L2082)）。Wine 11.19 中完全相同（从第 2068 行开始）。

<pre>
   2068  static LRESULT
   2069  TREEVIEW_SetInsertMark(TREEVIEW_INFO *infoPtr, BOOL wParam, HTREEITEM item)
   2070  {
   2071      TRACE("%d %p\n", wParam, item);
   2072  
<b>►  2073      if (!TREEVIEW_ValidItem(infoPtr, item))</b>
<b>►  2074          return 0;</b>
   2075  
   2076      infoPtr-&gt;insertBeforeorAfter = wParam;
   2077      infoPtr-&gt;insertMarkItem = item;
   2078  
   2079      TREEVIEW_Invalidate(infoPtr, NULL);
   2080  
   2081      return 1;
   2082  }
</pre>

## 2. 触发条件

### 触发条件：`lParam` 为 NULL

微软文档规定：传 NULL 表示取消插入标记。

| 调用 | Windows | Wine |
|---|---|---|
| 传有效的节点 | 返回 1 | 返回 1（一致） |
| 传 NULL | 返回 **1** | 返回 **0** |
| 再传一次 NULL | 返回 **1** | 返回 **0** |

后果：程序在拖放时显示插入标记，拖放结束后取消不掉。v5 和 v6 控件相同。Explorer++ 有 1 个测试因此失败（`TreeView.cpp:767`）。

## 3. 原因

第 2073 行先检查节点是否有效。NULL 不是有效节点，于是直接返回 0，后面清除标记的代码没有执行。

## 4. 修复方案

- 节点为 NULL 时，清除保存的标记、重画控件并返回 1。
- 其他无效的句柄仍返回 0。
- 检查绘制代码：标记为空时应什么也不画。
- 现有测试 `test_get_set_insertmark` 只测了标记的颜色，建议加上设置和取消标记。

## 5. 相关的 Wine bug 报告

没有找到（搜索过 `SETINSERTMARK`、`insert mark`）。
