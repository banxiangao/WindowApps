# ParseURLW 接受含有非英文字母的协议名

| | |
|---|---|
| 建议的英文标题 | kernelbase: ParseURLW() accepts non-ASCII letters in the URL scheme |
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
<b>►  2787      while (*ptr &amp;&amp; (iswalnum(*ptr) || *ptr == '-' || *ptr == '+' || *ptr == '.'))</b>
   2788          ptr++;
   2789  
   2790      if (*ptr != ':' || ptr &lt;= url + 1)
   2791      {
   2792          result-&gt;pszProtocol = NULL;
   2793          return URL_E_INVALID_SYNTAX;
   2794      }
   2795  
   2796      result-&gt;pszProtocol = url;
   2797      result-&gt;cchProtocol = ptr - url;
   2798      result-&gt;pszSuffix = ptr + 1;
   2799      result-&gt;cchSuffix = lstrlenW(result-&gt;pszSuffix);
   2800      result-&gt;nScheme = get_scheme_code(url, ptr - url);
   2801  
   2802      return S_OK;
   2803  }
</pre>

## 2. 触发条件

### 触发条件：协议名里有带重音的拉丁字母

| 输入 | Windows | Wine |
|---|---|---|
| `éé:x` | 失败，`0x80041001`（`URL_E_INVALID_SYNTAX`） | **成功**，协议名 `éé` |
| `aé:x` | 失败，`0x80041001` | **成功**，协议名 `aé` |
| `中文:x` | 失败 | 失败（一致） |

影响小。网址标准规定协议名只能用英文字母、数字和 `+ - .`。

## 3. 原因

第 2787 行用 `iswalnum` 判断字母和数字。这个函数把 `é` 也算作字母。

## 4. 修复方案

- 只接受 ASCII 范围内的字母和数字。
- 同一个文件第 2726 行的 `parse_scheme` 已经加了这个限制，可以直接使用它。
- `ParseURLA` 用的是 `isalnum`，结果可能随语言环境变化。这一点只读了源码，没有测，建议一起检查。

## 5. 相关的 Wine bug 报告

没有找到（搜索过 `ParseURL`）。
