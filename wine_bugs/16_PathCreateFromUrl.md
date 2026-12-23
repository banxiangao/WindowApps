# PathCreateFromUrl 对以 .. 或 . 结尾的网址少加一个反斜杠

| | |
|---|---|
| 建议的英文标题 | kernelbase: PathCreateFromUrl() doesn't append a backslash when the last segment is "." or ".." |
| 组件 | shlwapi（代码在 kernelbase） |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/kernelbase/path.c`**，函数 `PathCreateFromUrlW`，第 3020–3150 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/kernelbase/path.c#L3020-L3150)）。Wine 11.19 中完全相同（从第 3020 行开始）。

<pre>
   3020  HRESULT WINAPI PathCreateFromUrlW(const WCHAR *url, WCHAR *path, DWORD *pcchPath, DWORD dwReserved)
   3021  {
   3022      DWORD nslashes, unescape, len;
   3023      const WCHAR *src;
   3024      WCHAR *tpath, *dst;
   3025      HRESULT hr = S_OK;
   3026  
   3027      TRACE("%s, %p, %p, %#lx\n", wine_dbgstr_w(url), path, pcchPath, dwReserved);
   3028  
   3029      if (!url || !path || !pcchPath || !*pcchPath)
   3030          return E_INVALIDARG;
   3031  
   3032      if (wcsnicmp( url, L"file:", 5))
   3033          return E_INVALIDARG;
   3034  
   3035      url += 5;
   3036  
   3037      src = url;
   3038      nslashes = 0;
   3039      while (*src == '/' || *src == '\\')
   3040      {
   3041          nslashes++;
   3042          src++;
   3043      }
   3044  
   3045      /* We need a temporary buffer so we can compute what size to ask for.
   3046       * We know that the final string won't be longer than the current pszUrl
   3047       * plus at most two backslashes. All the other transformations make it
   3048       * shorter.
   3049       */
   3050      len = 2 + lstrlenW(url) + 1;
   3051      if (*pcchPath &lt; len)
   3052          tpath = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
   3053      else
   3054          tpath = path;
   3055  
   3056      len = 0;
   3057      dst = tpath;
   3058      unescape = 1;
   3059      switch (nslashes)
   3060      {
   3061      case 0:
   3062          /* 'file:' + escaped DOS path */
   3063          break;
   3064      case 1:
   3065          /* 'file:/' + escaped DOS path */
   3066          /* fall through */
   3067      case 3:
   3068          /* 'file:///' (implied localhost) + escaped DOS path */
   3069          if (!is_escaped_drive_spec( src ))
   3070              src -= 1;
   3071          break;
   3072      case 2:
   3073          if (lstrlenW(src) &gt;= 10 &amp;&amp; !wcsnicmp( src, L"localhost", 9) &amp;&amp; (src[9] == '/' || src[9] == '\\'))
   3074          {
   3075              /* 'file://localhost/' + escaped DOS path */
   3076              src += 10;
   3077          }
   3078          else if (is_escaped_drive_spec( src ))
   3079          {
   3080              /* 'file://' + unescaped DOS path */
   3081              unescape = 0;
   3082          }
   3083          else
   3084          {
   3085              /*    'file://hostname:port/path' (where path is escaped)
   3086               * or 'file:' + escaped UNC path (\\server\share\path)
   3087               * The second form is clearly specific to Windows and it might
   3088               * even be doing a network lookup to try to figure it out.
   3089               */
   3090              while (*src &amp;&amp; *src != '/' &amp;&amp; *src != '\\')
   3091                  src++;
   3092              len = src - url;
   3093              StrCpyNW(dst, url, len + 1);
   3094              dst += len;
   3095              if (*src &amp;&amp; is_escaped_drive_spec( src + 1 ))
   3096              {
   3097                  /* 'Forget' to add a trailing '/', just like Windows */
   3098                  src++;
   3099              }
   3100          }
   3101          break;
   3102      case 4:
   3103          /* 'file://' + unescaped UNC path (\\server\share\path) */
   3104          unescape = 0;
   3105          if (is_escaped_drive_spec( src ))
   3106              break;
   3107          /* fall through */
   3108      default:
   3109          /* 'file:/...' + escaped UNC path (\\server\share\path) */
   3110          src -= 2;
   3111      }
   3112  
<b>►  3113      /* Copy the remainder of the path */</b>
<b>►  3114      len += lstrlenW(src);</b>
<b>►  3115      lstrcpyW(dst, src);</b>
   3116  
<b>►  3117       /* First do the Windows-specific path conversions */</b>
<b>►  3118      for (dst = tpath; *dst; dst++)</b>
<b>►  3119          if (*dst == '/') *dst = '\\';</b>
<b>►  3120      if (is_escaped_drive_spec( tpath ))</b>
<b>►  3121          tpath[1] = ':'; /* c| -&gt; c: */</b>
   3122  
   3123      /* And only then unescape the path (i.e. escaped slashes are left as is) */
   3124      if (unescape)
   3125      {
<b>►  3126          hr = UrlUnescapeW(tpath, NULL, &amp;len, URL_UNESCAPE_INPLACE);</b>
   3127          if (hr == S_OK)
   3128          {
   3129              /* When working in-place UrlUnescapeW() does not set len */
   3130              len = lstrlenW(tpath);
   3131          }
   3132      }
   3133  
   3134      if (*pcchPath &lt; len + 1)
   3135      {
   3136          hr = E_POINTER;
   3137          *pcchPath = len + 1;
   3138      }
   3139      else
   3140      {
   3141          *pcchPath = len;
   3142          if (tpath != path)
   3143              lstrcpyW(path, tpath);
   3144      }
   3145      if (tpath != path)
   3146          HeapFree(GetProcessHeap(), 0, tpath);
   3147  
   3148      TRACE("Returning (%lu) %s\n", *pcchPath, wine_dbgstr_w(path));
   3149      return hr;
   3150  }
</pre>

## 2. 触发条件

### 触发条件 1：最后一段是 `..`

| 输入 | Windows | Wine |
|---|---|---|
| `file:///c:/a/..` | `c:\a\..\` | `c:\a\..` |
| `file://srv/sh/..` | `\\srv\sh\..\` | `\\srv\sh\..` |
| `file:..` | `..\` | `..` |

### 触发条件 2：最后一段是 `.`

| 输入 | Windows | Wine |
|---|---|---|
| `file:///c:/a/.` | `c:\a\.\` | `c:\a\.` |
| `file:.` | `.\` | `.` |

两边一致的例子：`file:///c:/a/../b`（`..` 不在最后）、`file:///c:/a..`（不是单独一段）。影响小。

## 3. 原因

Wine 把剩余部分原样复制，只替换斜杠和还原转义字符（第 3113–3132 行），没有检查最后一段是不是 `.` 或 `..`。

## 4. 修复方案

- 转换完成后，如果最后一段正好是 `.` 或 `..`，在结尾加一个反斜杠。
- 返回的长度、"缓冲区太小"时要求的长度，以及临时缓冲区的大小，都要多算一个字符。
- 含有查询部分（`?`）、片段（`#`）或转义的点（`%2e`）的网址没有测，写测试时应先在 Windows 上确认。

## 5. 相关的 Wine bug 报告

没有找到相同的报告（搜索过 `PathCreateFromUrl`）。
