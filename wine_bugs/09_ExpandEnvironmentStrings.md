# 前面有单独的 % 时，后面的环境变量不展开

| | |
|---|---|
| 建议的英文标题 | ntdll: RtlExpandEnvironmentStrings() doesn't expand a variable that follows an unmatched "%" |
| 组件 | ntdll（`ExpandEnvironmentStringsW/A`、`RtlExpandEnvironmentStrings`） |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/ntdll/env.c`**，函数 `RtlExpandEnvironmentStrings`，第 383–456 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/ntdll/env.c#L383-L456)）。Wine 11.19 中完全相同（从第 383 行开始）。

<pre>
    383  NTSTATUS WINAPI RtlExpandEnvironmentStrings( const WCHAR *renv, WCHAR *src, SIZE_T src_len,
    384                                               WCHAR *dst, SIZE_T count, SIZE_T *plen )
    385  {
    386      SIZE_T len, copy, total_size = 1;  /* 1 for terminating '\0' */
    387      LPCWSTR env, var;
    388  
    389      if (!renv)
    390      {
    391          RtlAcquirePebLock();
    392          env = NtCurrentTeb()-&gt;Peb-&gt;ProcessParameters-&gt;Environment;
    393      }
    394      else env = renv;
    395  
    396      while (src_len)
    397      {
    398          if (*src != '%')
    399          {
    400              for (len = 0; len &lt; src_len; len++) if (src[len] == '%') break;
    401              var = src;
    402              src += len;
    403              src_len -= len;
    404              copy = len;
    405          }
    406          else  /* we are at the start of a variable */
    407          {
<b>►   408              for (len = 1; len &lt; src_len; len++) if (src[len] == '%') break;</b>
<b>►   409              if (len &lt; src_len)</b>
    410              {
    411                  if ((var = ENV_FindVariable( env, src + 1, len - 1 )))
    412                  {
    413                      src += len + 1;  /* Skip the variable name */
    414                      src_len -= len + 1;
    415                      len = wcslen(var);
    416                      copy = len;
    417                      if (count &lt;= copy) /* Either copy the entire value, or nothing at all */
    418                          copy = 0;
    419                      if (count &amp;&amp; dst)  /* When the variable is the last thing that fits into dst, the string is null terminated */
    420                         dst[copy] = 0;  /* Either right after, or if it doesn't fit, where it would start */
    421                  }
<b>►   422                  else</b>
<b>►   423                  {</b>
<b>►   424                      var = src;  /* Copy original name instead */</b>
<b>►   425                      len++;</b>
<b>►   426                      src += len;</b>
<b>►   427                      src_len -= len;</b>
<b>►   428                      copy = len;</b>
<b>►   429                  }</b>
    430              }
    431              else  /* unfinished variable name, ignore it */
    432              {
    433                  var = src;
    434                  src += len;
    435                  src_len = 0;
    436                  copy = len;
    437              }
    438          }
    439          total_size += len;
    440          if (count &amp;&amp; dst)
    441          {
    442              if (count &lt; len) len = count;
    443              if (count &lt;= copy) copy = count - 1; /* If the buffer is too small, we copy one character less */
    444              memcpy(dst, var, copy * sizeof(WCHAR));
    445              count -= len;
    446              dst += copy;
    447          }
    448      }
    449  
    450      if (!renv) RtlReleasePebLock();
    451  
    452      if (count &amp;&amp; dst) *dst = '\0';
    453      if (plen) *plen = total_size;
    454  
    455      return (count) ? STATUS_SUCCESS : STATUS_BUFFER_TOO_SMALL;
    456  }
</pre>

## 2. 触发条件

以下 `RV` 的值是 `value`，`nope` 不存在。

### 触发条件 1：文字里有单独的百分号

| 输入 | Windows | Wine |
|---|---|---|
| `50% off %RV%` | `50% off value` | `50% off %RV%` |
| `% %RV%` | `% value` | `% %RV%` |

### 触发条件 2：不存在的变量和后面的变量共用一个 `%`

| 输入 | Windows | Wine |
|---|---|---|
| `%nope%RV%` | `%nopevalue` | `%nope%RV%` |

### 触发条件 3：连续两个 `%`

| 输入 | Windows | Wine |
|---|---|---|
| `%%RV%` | `%value` | `%%RV%` |
| `%%RV%%` | `%value%` | `%%RV%%` |

三种情况下，返回的长度也跟着不对：只查询所需大小时，`50% off %RV%` 在 Windows 上是 14，在 Wine 上是 13。ANSI 版本相同。
两边一致的例子：`%nope% %RV%`、`%nope%%RV%`、`%%%RV%`、`%RV%%`。

## 3. 原因

找不到变量时（第 422–429 行），代码把**两个**百分号连同中间的文字一起照抄，并跳到第二个百分号之后。但第二个百分号可能正是下一个变量的开头。
Windows 只照抄到第二个百分号**之前**，再从第二个百分号重新开始找。

## 4. 修复方案

- 找不到变量时，只输出第一个百分号和名字，不包括第二个百分号；下一轮从第二个百分号开始。
- 不要改变缓冲区不够时的行为。`dlls/kernel32/tests/environ.c` 的 `test_ExpandEnvironmentStringsW` 有 49 项专门测这个，其中 34–48 项是找不到变量的情况。
- 建议把上面的例子加进这个测试。

## 5. 相关的 Wine bug 报告

没有找到（搜索过 `ExpandEnvironmentStrings`、`environment variable percent`，找到的都是别的函数）。
