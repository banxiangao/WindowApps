# TreeView 节点已经没有子节点，却仍然是展开状态

| | |
|---|---|
| 建议的英文标题 | comctl32/treeview: TVM_SETITEM with I_CHILDRENCALLBACK doesn't clear TVIS_EXPANDED on items without children |
| 组件 | comctl32 |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/comctl32/treeview.c`**，函数 `TREEVIEW_DoSetItemT`，第 1164–1280 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/treeview.c#L1164-L1280)）。Wine 11.19 中完全相同（从第 1164 行开始）。

<pre>
   1164  static BOOL
   1165  TREEVIEW_DoSetItemT(const TREEVIEW_INFO *infoPtr, TREEVIEW_ITEM *item,
   1166                     const TVITEMEXW *tvItem, BOOL isW)
   1167  {
   1168      UINT callbackClear = 0;
   1169      UINT callbackSet = 0;
   1170  
   1171      TRACE("item %p\n", item);
   1172      /* Do this first in case it fails. */
   1173      if (tvItem-&gt;mask &amp; TVIF_TEXT)
   1174      {
   1175          item-&gt;textWidth = 0; /* force width recalculation */
   1176  
   1177          /* Covers != TEXTCALLBACKA too, and undocumented: pszText of NULL also means TEXTCALLBACK */
   1178          if (tvItem-&gt;pszText != LPSTR_TEXTCALLBACKW &amp;&amp; tvItem-&gt;pszText != NULL)
   1179          {
   1180              int len;
   1181              LPWSTR newText;
   1182              if (isW)
   1183                  len = lstrlenW(tvItem-&gt;pszText) + 1;
   1184              else
   1185                  len = MultiByteToWideChar(CP_ACP, 0, (LPSTR)tvItem-&gt;pszText, -1, NULL, 0);
   1186  
   1187              /* Allocate new block to make pointer comparison in item_changed() work. */
   1188              newText = Alloc(len * sizeof(WCHAR));
   1189  
   1190              if (newText == NULL) return FALSE;
   1191  
   1192              callbackClear |= TVIF_TEXT;
   1193  
   1194              Free(item-&gt;pszText);
   1195              item-&gt;pszText = newText;
   1196              item-&gt;cchTextMax = len;
   1197              if (isW)
   1198                  lstrcpynW(item-&gt;pszText, tvItem-&gt;pszText, len);
   1199              else
   1200                  MultiByteToWideChar(CP_ACP, 0, (LPSTR)tvItem-&gt;pszText, -1,
   1201                                      item-&gt;pszText, len);
   1202  
   1203              TRACE("setting text %s, item %p\n", debugstr_w(item-&gt;pszText), item);
   1204          }
   1205          else
   1206          {
   1207              callbackSet |= TVIF_TEXT;
   1208              item-&gt;pszText = ReAlloc(item-&gt;pszText, TEXT_CALLBACK_SIZE * sizeof(WCHAR));
   1209              item-&gt;cchTextMax = TEXT_CALLBACK_SIZE;
   1210              TRACE("setting callback, item %p\n", item);
   1211          }
   1212      }
   1213  
<b>►  1214      if (tvItem-&gt;mask &amp; TVIF_CHILDREN)</b>
<b>►  1215      {</b>
<b>►  1216          item-&gt;cChildren = tvItem-&gt;cChildren;</b>
   1217  
<b>►  1218          if (item-&gt;cChildren == I_CHILDRENCALLBACK)</b>
<b>►  1219              callbackSet |= TVIF_CHILDREN;</b>
<b>►  1220          else</b>
<b>►  1221              callbackClear |= TVIF_CHILDREN;</b>
<b>►  1222      }</b>
   1223  
   1224      if (tvItem-&gt;mask &amp; TVIF_IMAGE)
   1225      {
   1226          item-&gt;iImage = tvItem-&gt;iImage;
   1227  
   1228          if (item-&gt;iImage == I_IMAGECALLBACK)
   1229              callbackSet |= TVIF_IMAGE;
   1230          else
   1231              callbackClear |= TVIF_IMAGE;
   1232      }
   1233  
   1234      if (tvItem-&gt;mask &amp; TVIF_SELECTEDIMAGE)
   1235      {
   1236          item-&gt;iSelectedImage = tvItem-&gt;iSelectedImage;
   1237  
   1238          if (item-&gt;iSelectedImage == I_IMAGECALLBACK)
   1239              callbackSet |= TVIF_SELECTEDIMAGE;
   1240          else
   1241              callbackClear |= TVIF_SELECTEDIMAGE;
   1242      }
   1243  
   1244      if (tvItem-&gt;mask &amp; TVIF_EXPANDEDIMAGE)
   1245      {
   1246          item-&gt;iExpandedImage = tvItem-&gt;iExpandedImage;
   1247  
   1248          if (item-&gt;iExpandedImage == I_IMAGECALLBACK)
   1249              callbackSet |= TVIF_EXPANDEDIMAGE;
   1250          else
   1251              callbackClear |= TVIF_EXPANDEDIMAGE;
   1252      }
   1253  
   1254      if (tvItem-&gt;mask &amp; TVIF_PARAM)
   1255          item-&gt;lParam = tvItem-&gt;lParam;
   1256  
   1257      /* If the application sets TVIF_INTEGRAL without
   1258       * supplying a TVITEMEX structure, it's toast. */
   1259      if (tvItem-&gt;mask &amp; TVIF_INTEGRAL)
   1260          item-&gt;iIntegral = tvItem-&gt;iIntegral;
   1261  
   1262      if (tvItem-&gt;mask &amp; TVIF_STATE)
   1263      {
   1264          UINT stateNew;
   1265          TRACE("prevstate 0x%x, state 0x%x, mask 0x%x\n", item-&gt;state, tvItem-&gt;state,
   1266                tvItem-&gt;stateMask);
   1267          stateNew = (item-&gt;state &amp; ~tvItem-&gt;stateMask) | (tvItem-&gt;state &amp; tvItem-&gt;stateMask);
   1268          TREEVIEW_ChangeItemState(infoPtr, item, stateNew);
   1269      }
   1270  
   1271      if (tvItem-&gt;mask &amp; TVIF_STATEEX)
   1272      {
   1273          FIXME("New extended state: 0x%x\n", tvItem-&gt;uStateEx);
   1274      }
   1275  
   1276      item-&gt;callbackMask |= callbackSet;
   1277      item-&gt;callbackMask &amp;= ~callbackClear;
   1278  
   1279      return TRUE;
   1280  }
</pre>

## 2. 触发条件

### 触发条件：展开的节点失去了所有子节点，再把 `cChildren` 设为 `I_CHILDRENCALLBACK`

步骤：建一个父节点和一个子节点；展开父节点；删除子节点；用 `TVM_SETITEM` 设置父节点的 `cChildren`；查看父节点的状态。

| 剩下的子节点 | 设置的 `cChildren` | Windows | Wine |
|---|---|---|---|
| 0 个 | `I_CHILDRENCALLBACK` | 展开状态**被清除** | **仍是展开** |
| 0 个 | 0 或 1 | 仍是展开 | 仍是展开（一致） |
| 1 个 | `I_CHILDRENCALLBACK`、0 或 1 | 仍是展开 | 仍是展开（一致） |

第一种情况下，Windows 还会清除 `TVIS_EXPANDEDONCE`。v5 和 v6 控件相同。
可能的后果（从源码推断，没有测）：节点以后又有了子节点时，Wine 认为它已经展开，不会再发展开通知。Explorer++ 的 `TreeViewTest.MoveNodeCollapsesParent` 因此失败。

## 3. 原因

第 1214–1222 行只保存新的 `cChildren` 值，没有检查节点还有没有子节点，也不改展开状态。微软文档没有写明这个行为，它是从上面 6 种组合的实测中得到的。

## 4. 修复方案

- 设置为 `I_CHILDRENCALLBACK` 时，如果节点没有子节点，就清除 `TVIS_EXPANDED` 和 `TVIS_EXPANDEDONCE`。
- 其他值不处理。
- 插入节点也会调用这个函数。新节点本来就没有展开，应该不受影响，但要跑一遍全部 TreeView 测试确认。
- 建议把上面的 6 种组合加进 `dlls/comctl32/tests/treeview.c`。

## 5. 相关的 Wine bug 报告

- [56431](https://bugs.winehq.org/show_bug.cgi?id=56431)（未确认）：**可能相关，没有验证。** 一个 .NET 程序的 TreeView 展开再收起后，加号消失，不能再展开。
