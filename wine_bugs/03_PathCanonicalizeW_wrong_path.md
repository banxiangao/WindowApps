# PathCanonicalizeW 把合法路径改成另一个路径

| | |
|---|---|
| 建议的英文标题 | kernelbase: PathCanonicalizeW() returns a wrong path for names starting with two dots, "\\?\" prefixes and trailing dots |
| 组件 | shlwapi（代码在 kernelbase） |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/kernelbase/path.c`**，函数 `PathCanonicalizeW`，第 1276–1367 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/kernelbase/path.c#L1276-L1367)）。Wine 11.19 中完全相同（从第 1276 行开始）。

<pre>
   1276  BOOL WINAPI PathCanonicalizeW(WCHAR *buffer, const WCHAR *path)
   1277  {
   1278      const WCHAR *src = path;
   1279      WCHAR *dst = buffer;
   1280  
   1281      TRACE("%p, %s\n", buffer, wine_dbgstr_w(path));
   1282  
   1283      if (dst)
   1284          *dst = '\0';
   1285  
   1286      if (!dst || !path)
   1287      {
   1288          SetLastError(ERROR_INVALID_PARAMETER);
   1289          return FALSE;
   1290      }
   1291  
   1292      if (!*path)
   1293      {
   1294          *buffer++ = '\\';
   1295          *buffer = '\0';
   1296          return TRUE;
   1297      }
   1298  
<b>►  1299      /* Copy path root */</b>
<b>►  1300      if (*src == '\\')</b>
<b>►  1301      {</b>
<b>►  1302          *dst++ = *src++;</b>
<b>►  1303      }</b>
<b>►  1304      else if (*src &amp;&amp; src[1] == ':')</b>
<b>►  1305      {</b>
<b>►  1306          /* X:\ */</b>
<b>►  1307          *dst++ = *src++;</b>
<b>►  1308          *dst++ = *src++;</b>
<b>►  1309          if (*src == '\\')</b>
<b>►  1310              *dst++ = *src++;</b>
<b>►  1311      }</b>
   1312  
   1313      /* Canonicalize the rest of the path */
   1314      while (*src)
   1315      {
   1316          if (*src == '.')
   1317          {
<b>►  1318              if (src[1] == '\\' &amp;&amp; (src == path || src[-1] == '\\' || src[-1] == ':'))</b>
   1319              {
   1320                  src += 2; /* Skip .\ */
   1321              }
<b>►  1322              else if (src[1] == '.' &amp;&amp; dst != buffer &amp;&amp; dst[-1] == '\\')</b>
   1323              {
   1324                  /* \.. backs up a directory, over the root if it has no \ following X:.
   1325                   * .. is ignored if it would remove a UNC server name or initial \\
   1326                   */
   1327                  if (dst != buffer)
   1328                  {
   1329                      *dst = '\0'; /* Allow PathIsUNCServerShareA test on lpszBuf */
   1330                      if (dst &gt; buffer + 1 &amp;&amp; dst[-1] == '\\' &amp;&amp; (dst[-2] != '\\' || dst &gt; buffer + 2))
   1331                      {
<b>►  1332                          if (dst[-2] == ':' &amp;&amp; (dst &gt; buffer + 3 || dst[-3] == ':'))</b>
   1333                          {
   1334                              dst -= 2;
   1335                              while (dst &gt; buffer &amp;&amp; *dst != '\\')
   1336                                  dst--;
   1337                              if (*dst == '\\')
   1338                                  dst++; /* Reset to last '\' */
   1339                              else
   1340                                  dst = buffer; /* Start path again from new root */
   1341                          }
<b>►  1342                          else if (dst[-2] != ':' &amp;&amp; !PathIsUNCServerShareW(buffer))</b>
   1343                              dst -= 2;
   1344                      }
   1345                      while (dst &gt; buffer &amp;&amp; *dst != '\\')
   1346                          dst--;
   1347                      if (dst == buffer)
   1348                      {
   1349                          *dst++ = '\\';
   1350                          src++;
   1351                      }
   1352                  }
   1353                  src += 2; /* Skip .. in src path */
   1354              }
   1355              else
   1356                  *dst++ = *src++;
   1357          }
   1358          else
   1359              *dst++ = *src++;
   1360      }
   1361  
<b>►  1362      /* Append \ to naked drive specs */</b>
<b>►  1363      if (dst - buffer == 2 &amp;&amp; dst[-1] == ':')</b>
<b>►  1364          *dst++ = '\\';</b>
<b>►  1365      *dst++ = '\0';</b>
   1366      return TRUE;
   1367  }
</pre>

## 2. 触发条件

### 触发条件 1：某一段以两个点开头，但不是 `..`（最严重）

| 输入 | Windows | Wine |
|---|---|---|
| `D:\docs\..notes\x` | `D:\docs\..notes\x` | `D:notes\x` |
| `D:\p\q\..x` | `D:\p\q\..x` | `D:\px` |
| `D:\p\...\q` | `D:\p\...\q` | `D:.\q` |
| `D:\...` | `D:\` | `D:.` |

`..notes` 是合法的文件名。Wine 返回成功，结果却指向另一个文件。调用它的函数也受影响：

| 调用 | Windows | Wine |
|---|---|---|
| `PathCombineW("D:\docs", "..notes")` | `D:\docs\..notes` | `D:notes` |
| `PathAppendW("D:\", "..notes")` | `D:\..notes` | `D:notes` |

### 触发条件 2：`\\?\` 前缀

| 输入 | Windows | Wine |
|---|---|---|
| `\\?\D:\p\..\q` | `D:\q` | `\\?\D:\q` |
| `\\?\UNC\srv\sh\p\..\q` | `\\srv\sh\q` | `\\?\UNC\srv\sh\q` |
| `\\?\D:\..` | `D:\` | `\\?` |

### 触发条件 3：以 `\.` 结尾

| 输入 | Windows | Wine |
|---|---|---|
| `D:\p\.` | `D:\p` | `D:\p\.` |
| `D:\.` | `D:\` | `D:\.` |

### 触发条件 4：以点结尾

| 输入 | Windows | Wine |
|---|---|---|
| `D:\p.` | `D:\p` | `D:\p.` |
| `D:\p...` | `D:\p` | `D:\p...` |

### 触发条件 5：以 `.` 或 `..` 开头

| 输入 | Windows | Wine |
|---|---|---|
| `..\p` | `p` | `..\p` |
| `..\..\p` | `p` | `\p` |
| `.`、`..` | `\` | `.`、`..` |

### 触发条件 6：盘符后面直接是点

| 输入 | Windows | Wine |
|---|---|---|
| `D:.`、`D:..` | `D:\` | `D:.`、`D:..` |
| `D:.\p` | `D:.\p` | `D:p` |

### 触发条件 7：网络路径退到共享目录以上

| 输入 | Windows | Wine |
|---|---|---|
| `\\srv\sh\..\..\p` | `\\p` | `\\srv\p` |
| `\\srv\..` | `\` | `\\srv` |

触发条件 2 影响 Explorer++ 的两个测试 `TransformPathTest`。

## 3. 原因

这是一份单独手写的实现，每种触发条件对应一处判断：

| 触发条件 | 原因 |
|---|---|
| 1 | 第 1322 行只看前面是不是 `\`、后面是不是两个点，没有确认第三个字符是 `\` 或结尾。于是 `..notes` 被当成"上一级目录" |
| 2 | 第 1299–1311 行只认识 `\` 和 `X:` 两种根，不认识 `\\?\`。`\\?\D:\..` 还会在第 1332 行一直退到盘符前面 |
| 3 | 第 1318 行只处理后面还有 `\` 的 `.` |
| 4 | 第 1362–1365 行收尾时没有去掉结尾的点 |
| 5 | 第 1322 行要求前面已经有 `\`，所以路径开头的 `..` 原样保留 |
| 6 | 收尾时只处理刚好是 `X:` 的结果；第 1318 行又把 `:` 后面的 `.\` 当成可以删掉的一段 |
| 7 | 第 1342 行遇到"服务器\共享"就不再后退 |

在 Windows 上，我们测过的每个输入，`PathCanonicalizeW` 和 `PathCchCanonicalizeEx` 的结果都相同（两批共 78 个，有少量重复）。
Wine 的 `PathCchCanonicalizeEx` 对上面列出的输入也都正确。所以正确的逻辑已经有了，只是这个函数没有用。

## 4. 修复方案

- 让 `PathCanonicalizeW` 调用 `PathCchCanonicalizeEx`（缓冲区大小 `MAX_PATH`，标志为 0），把失败的结果换成错误码并返回 `FALSE`。
- 保留现在对空指针和空字符串的处理。
- 改完以后，盘符后面没有反斜杠的路径（如 `D:p\.\q`）会受 [04](04_PathAllocCanonicalize.md) 影响：现在 Wine 对它是对的，改完反而会错。所以两个要一起修，或者先修 04。
- 合并前要跑 `dlls/shlwapi/tests/path.c`，它也测 `PathCombine` 和 `PathAppend`。

## 5. 相关的 Wine bug 报告

- **[58129](https://bugs.winehq.org/show_bug.cgi?id=58129)（未确认）：和触发条件 1 是同一个 bug。** 标题是 "PathCombineW does not manage path starting with dots"，报告人已经指出原因在 `PathCanonicalizeW`，并提了一个草稿合并请求 [!9414](https://gitlab.winehq.org/wine/wine/-/merge_requests/9414)。**建议把本文的数据补充到那个报告里，不要新开。**
- [47766](https://bugs.winehq.org/show_bug.cgi?id=47766)（已修复，Wine 4.17）：`PathAllocCanonicalize` 以前有同样的错误，已经改好，可以作为参考。
- [60844](https://bugs.winehq.org/show_bug.cgi?id=60844)（未确认）：同一函数的越界读取。
