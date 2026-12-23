# ParseURL 对 file: 网址多返回了斜杠

| | |
|---|---|
| 建议的英文标题 | kernelbase: ParseURL() doesn't skip the leading slashes of "file:" URLs in pszSuffix |
| 组件 | shlwapi（代码在 kernelbase） |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/kernelbase/path.c`**，函数 `ParseURLW`，第 2778–2803 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/kernelbase/path.c#L2778-L2803)）。Wine 11.19 中完全相同（从第 2778 行开始）。

<pre>
   2778  HRESULT WINAPI ParseURLW(const WCHAR *url, PARSEDURLW *result)
   2779  {
   2780      const WCHAR *ptr = url;
   2781  
   2782      TRACE("%s, %p\n", wine_dbgstr_w(url), result);
   2783  
   2784      if (result-&gt;cbSize != sizeof(*result))
   2785          return E_INVALIDARG;
   2786  
   2787      while (*ptr &amp;&amp; (iswalnum(*ptr) || *ptr == '-' || *ptr == '+' || *ptr == '.'))
   2788          ptr++;
   2789  
   2790      if (*ptr != ':' || ptr &lt;= url + 1)
   2791      {
   2792          result-&gt;pszProtocol = NULL;
   2793          return URL_E_INVALID_SYNTAX;
   2794      }
   2795  
   2796      result-&gt;pszProtocol = url;
<b>►  2797      result-&gt;cchProtocol = ptr - url;</b>
<b>►  2798      result-&gt;pszSuffix = ptr + 1;</b>
<b>►  2799      result-&gt;cchSuffix = lstrlenW(result-&gt;pszSuffix);</b>
   2800      result-&gt;nScheme = get_scheme_code(url, ptr - url);
   2801  
   2802      return S_OK;
   2803  }
</pre>

**`dlls/kernelbase/path.c`**，函数 `ParseURLA`，第 2747–2776 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/kernelbase/path.c#L2747-L2776)）。Wine 11.19 中完全相同（从第 2747 行开始）。

<pre>
   2747  HRESULT WINAPI ParseURLA(const char *url, PARSEDURLA *result)
   2748  {
   2749      WCHAR scheme[INTERNET_MAX_SCHEME_LENGTH];
   2750      const char *ptr = url;
   2751      int len;
   2752  
   2753      TRACE("%s, %p\n", wine_dbgstr_a(url), result);
   2754  
   2755      if (result-&gt;cbSize != sizeof(*result))
   2756          return E_INVALIDARG;
   2757  
   2758      while (*ptr &amp;&amp; (isalnum( *ptr ) || *ptr == '-' || *ptr == '+' || *ptr == '.'))
   2759          ptr++;
   2760  
   2761      if (*ptr != ':' || ptr &lt;= url + 1)
   2762      {
   2763          result-&gt;pszProtocol = NULL;
   2764          return URL_E_INVALID_SYNTAX;
   2765      }
   2766  
   2767      result-&gt;pszProtocol = url;
   2768      result-&gt;cchProtocol = ptr - url;
<b>►  2769      result-&gt;pszSuffix = ptr + 1;</b>
<b>►  2770      result-&gt;cchSuffix = strlen(result-&gt;pszSuffix);</b>
   2771  
   2772      len = MultiByteToWideChar(CP_ACP, 0, url, ptr - url, scheme, ARRAY_SIZE(scheme));
   2773      result-&gt;nScheme = get_scheme_code(scheme, len);
   2774  
   2775      return S_OK;
   2776  }
</pre>

## 2. 触发条件

协议是 `file`（不分大小写），冒号后面有**两个或更多**正斜杠。表中是返回的 `pszSuffix`。

### 触发条件 1：两个斜杠

| 输入 | Windows | Wine |
|---|---|---|
| `file://srv/sh` | `srv/sh` | `//srv/sh` |
| `file://c:/a` | `c:/a` | `//c:/a` |

### 触发条件 2：三个或更多斜杠

| 输入 | Windows | Wine |
|---|---|---|
| `file:///c:/a` | `c:/a` | `///c:/a` |
| `file:////srv/sh` | `/srv/sh` | `////srv/sh` |

长度 `cchSuffix` 也跟着不同。`ParseURLA` 和 `ParseURLW` 都有这个问题。
两边一致的例子：`file:/c:/a`（只有一个斜杠，保留）、`file:\\\c:\a`（反斜杠，保留）、`http:///a`（别的协议，保留）。

## 3. 原因

第 2798 行和第 2769 行对所有协议一视同仁，后半部分总是从冒号之后开始。Windows 对 `file:` 有特殊处理：先去掉 `//`，如果后面还有一个 `/`，再去掉一个。

## 4. 修复方案

- 确定协议是 `file` 之后，按上面的规则调整后半部分的起点和长度。两个版本都要改。
- 不要影响别的协议。
- `dlls/shlwapi/tests/url.c` 的 `test_ParseURL` 假设后半部分总是紧跟冒号，而且没有 `file:` 网址。要给测试数据加一列"后半部分的起点"。
- 改之前先查一遍 Wine 内部谁用 `ParseURL` 处理 `file:` 网址，避免它们依赖现在的行为。

## 5. 相关的 Wine bug 报告

没有找到（搜索过 `ParseURL`）。
