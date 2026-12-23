# PathCchCanonicalizeEx 丢掉盘符后面的目录名

| | |
|---|---|
| 建议的英文标题 | kernelbase: PathAllocCanonicalize() drops directory names from drive-relative paths like "D:p\.\q" |
| 组件 | kernel32（代码在 kernelbase，Bugzilla 没有这个组件；`PathAllocCanonicalize`、`PathCchCanonicalizeEx`、`PathCchCanonicalize`） |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

`PathCchCanonicalizeEx` 直接调用下面这个函数。

**`dlls/kernelbase/path.c`**，函数 `PathAllocCanonicalize`，第 233–418 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/kernelbase/path.c#L233-L418)）。Wine 11.19 中完全相同（从第 233 行开始）。

<pre>
    233  HRESULT WINAPI PathAllocCanonicalize(const WCHAR *path_in, DWORD flags, WCHAR **path_out)
    234  {
    235      WCHAR *buffer, *dst;
    236      const WCHAR *src;
    237      const WCHAR *root_end;
    238      SIZE_T buffer_size, length;
    239  
    240      TRACE("%s %#lx %p\n", debugstr_w(path_in), flags, path_out);
    241  
    242      if (!path_in || !path_out
    243          || ((flags &amp; PATHCCH_FORCE_ENABLE_LONG_NAME_PROCESS) &amp;&amp; (flags &amp; PATHCCH_FORCE_DISABLE_LONG_NAME_PROCESS))
    244          || (flags &amp; (PATHCCH_FORCE_ENABLE_LONG_NAME_PROCESS | PATHCCH_FORCE_DISABLE_LONG_NAME_PROCESS)
    245              &amp;&amp; !(flags &amp; PATHCCH_ALLOW_LONG_PATHS))
    246          || ((flags &amp; PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH) &amp;&amp; (flags &amp; PATHCCH_ALLOW_LONG_PATHS)))
    247      {
    248          if (path_out) *path_out = NULL;
    249          return E_INVALIDARG;
    250      }
    251  
    252      length = lstrlenW(path_in);
    253      if ((length + 1 &gt; MAX_PATH &amp;&amp; !(flags &amp; (PATHCCH_ALLOW_LONG_PATHS | PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH)))
    254          || (length + 1 &gt; PATHCCH_MAX_CCH))
    255      {
    256          *path_out = NULL;
    257          return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    258      }
    259  
    260      /* PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH implies PATHCCH_DO_NOT_NORMALIZE_SEGMENTS */
    261      if (flags &amp; PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH) flags |= PATHCCH_DO_NOT_NORMALIZE_SEGMENTS;
    262  
    263      /* path length + possible \\?\ addition + possible \ addition + NUL */
    264      buffer_size = (length + 6) * sizeof(WCHAR);
    265      buffer = LocalAlloc(LMEM_ZEROINIT, buffer_size);
    266      if (!buffer)
    267      {
    268          *path_out = NULL;
    269          return E_OUTOFMEMORY;
    270      }
    271  
    272      src = path_in;
    273      dst = buffer;
    274  
    275      root_end = get_root_end(path_in);
    276      if (root_end) root_end = buffer + (root_end - path_in);
    277  
    278      /* Copy path root */
    279      if (root_end)
    280      {
    281          memcpy(dst, src, (root_end - buffer + 1) * sizeof(WCHAR));
    282          src += root_end - buffer + 1;
    283          if(PathCchStripPrefix(dst, length + 6) == S_OK)
    284          {
<b>►   285              /* Fill in \ in X:\ if the \ is missing */</b>
<b>►   286              if (is_drive_spec( dst ) &amp;&amp; dst[2]!= '\\')</b>
<b>►   287              {</b>
<b>►   288                  dst[2] = '\\';</b>
<b>►   289                  dst[3] = 0;</b>
<b>►   290              }</b>
    291              dst = buffer + lstrlenW(buffer);
    292              root_end = dst;
    293          }
    294          else
    295              dst += root_end - buffer + 1;
    296      }
    297  
    298      while (*src)
    299      {
    300          if (src[0] == '.')
    301          {
    302              if (src[1] == '.')
    303              {
    304                  /* Keep one . after * */
    305                  if (dst &gt; buffer &amp;&amp; dst[-1] == '*')
    306                  {
    307                      *dst++ = *src++;
    308                      continue;
    309                  }
    310  
    311                  /* Keep the .. if not surrounded by \ */
    312                  if ((src[2] != '\\' &amp;&amp; src[2]) || (dst &gt; buffer &amp;&amp; dst[-1] != '\\'))
    313                  {
    314                      *dst++ = *src++;
    315                      *dst++ = *src++;
    316                      continue;
    317                  }
    318  
    319                  /* Remove the \ before .. if the \ is not part of root */
    320                  if (dst &gt; buffer &amp;&amp; dst[-1] == '\\' &amp;&amp; (!root_end || dst - 1 &gt; root_end))
    321                  {
    322                      *--dst = '\0';
    323                      /* Remove characters until a \ is encountered */
    324                      while (dst &gt; buffer)
    325                      {
    326                          if (dst[-1] == '\\')
    327                          {
    328                              *--dst = 0;
    329                              break;
    330                          }
    331                          else
    332                              *--dst = 0;
    333                      }
    334                  }
    335                  /* Remove the extra \ after .. if the \ before .. wasn't deleted */
    336                  else if (src[2] == '\\')
    337                      src++;
    338  
    339                  src += 2;
    340              }
    341              else
    342              {
    343                  /* Keep the . if not surrounded by \ */
    344                  if ((src[1] != '\\' &amp;&amp; src[1]) || (dst &gt; buffer &amp;&amp; dst[-1] != '\\'))
    345                  {
    346                      *dst++ = *src++;
    347                      continue;
    348                  }
    349  
    350                  /* Remove the \ before . if the \ is not part of root */
    351                  if (dst &gt; buffer &amp;&amp; dst[-1] == '\\' &amp;&amp; (!root_end || dst - 1 &gt; root_end)) dst--;
    352                  /* Remove the extra \ after . if the \ before . wasn't deleted */
    353                  else if (src[1] == '\\')
    354                      src++;
    355  
    356                  src++;
    357              }
    358  
<b>►   359              /* If X:\ is not complete, then complete it */</b>
<b>►   360              if (is_drive_spec( buffer ) &amp;&amp; buffer[2] != '\\')</b>
<b>►   361              {</b>
<b>►   362                  root_end = buffer + 2;</b>
<b>►   363                  dst = buffer + 3;</b>
<b>►   364                  buffer[2] = '\\';</b>
<b>►   365                  /* If next character is \, use the \ to fill in */</b>
<b>►   366                  if (src[0] == '\\') src++;</b>
<b>►   367              }</b>
    368          }
    369          /* Copy over */
    370          else
    371              *dst++ = *src++;
    372      }
    373      /* End the path */
    374      *dst = 0;
    375  
    376      /* Strip multiple trailing . */
    377      if (!(flags &amp; PATHCCH_DO_NOT_NORMALIZE_SEGMENTS))
    378      {
    379          while (dst &gt; buffer &amp;&amp; dst[-1] == '.')
    380          {
    381              /* Keep a . after * */
    382              if (dst - 1 &gt; buffer &amp;&amp; dst[-2] == '*')
    383                  break;
    384              /* If . follow a : at the second character, remove the . and add a \ */
    385              else if (dst - 1 &gt; buffer &amp;&amp; dst[-2] == ':' &amp;&amp; dst - 2 == buffer + 1)
    386                  *--dst = '\\';
    387              else
    388                  *--dst = 0;
    389          }
    390      }
    391  
    392      /* If result path is empty, fill in \ */
    393      if (!*buffer)
    394      {
    395          buffer[0] = '\\';
    396          buffer[1] = 0;
    397      }
    398  
    399      /* Extend the path if needed */
    400      length = lstrlenW(buffer);
    401      if (((length + 1 &gt; MAX_PATH &amp;&amp; is_drive_spec( buffer ))
    402           || (is_drive_spec( buffer ) &amp;&amp; flags &amp; PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH))
    403          &amp;&amp; !(flags &amp; PATHCCH_FORCE_ENABLE_LONG_NAME_PROCESS))
    404      {
    405          memmove(buffer + 4, buffer, (length + 1) * sizeof(WCHAR));
    406          buffer[0] = '\\';
    407          buffer[1] = '\\';
    408          buffer[2] = '?';
    409          buffer[3] = '\\';
    410      }
    411  
    412      /* Add a trailing backslash to the path if needed */
    413      if (flags &amp; PATHCCH_ENSURE_TRAILING_SLASH)
    414          PathCchAddBackslash(buffer, buffer_size);
    415  
    416      *path_out = buffer;
    417      return S_OK;
    418  }
</pre>

## 2. 触发条件

两种触发都要求**盘符后面没有反斜杠**。`D:p` 表示"D 盘当前目录下的 p"，是合法的写法。

### 触发条件 1：路径里有 `\.\`，或以 `\.` 结尾

| 输入 | Windows | Wine |
|---|---|---|
| `D:p\.\q` | `D:p\q` | `D:\q` |
| `D:p\q\.\r` | `D:p\q\r` | `D:\r` |
| `D:p\.\` | `D:p\` | `D:\` |
| `D:p\.` | `D:p` | `D:\` |

目录名 `p`、`q` 丢失，结果变成 D 盘根目录下的另一个路径。函数返回成功。

### 触发条件 2：前面有 `\\?\`

| 输入 | Windows | Wine |
|---|---|---|
| `\\?\D:p\q` | `D:p\q` | `D:\p\q` |
| `\\?\D:p` | `D:p` | `D:\p` |

## 3. 原因

- 触发条件 1：第 359–367 行想把不完整的 `X:` 补成 `X:\`，但只检查了"第三个字符不是反斜杠"。对 `D:p`，第三个字符是目录名的开头。代码把它改成反斜杠，并把写入位置移回第四个字符，之前写好的内容就丢了。
- 触发条件 2：第 285–290 行去掉 `\\?\` 之后做同样的补全，也没有看后面还有没有内容。

## 4. 修复方案

- 触发条件 1：只有当缓冲区里**正好只有盘符** `X:` 时才补反斜杠；后面已经有内容时不动。
- 触发条件 2：只有当前缀后面**只有盘符**时才补。Windows 上 `\\?\D:` 的结果是 `D:\`，这种情况要保留。
- 建议在 `dlls/kernelbase/tests/path.c` 的 `alloccanonicalize_tests` 里加这些输入。现在那里只有 `C:a`，没有盘符相对路径加 `\.` 的情况。

## 5. 相关的 Wine bug 报告

没有找到相同的报告。[47766](https://bugs.winehq.org/show_bug.cgi?id=47766)（已修复）说的是同一个函数的另一个问题。
