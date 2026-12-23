# PathIsRelative 把冒号前的任何字符都当成盘符

| | |
|---|---|
| 建议的英文标题 | kernelbase: PathIsRelative() treats any character before a colon as a drive letter |
| 组件 | shlwapi（代码在 kernelbase） |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/kernelbase/path.c`**，函数 `PathIsRelativeW`，第 977–985 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/kernelbase/path.c#L977-L985)）。Wine 11.19 中完全相同（从第 977 行开始）。

<pre>
    977  BOOL WINAPI PathIsRelativeW(const WCHAR *path)
    978  {
    979      TRACE("%s\n", wine_dbgstr_w(path));
    980  
    981      if (!path || !*path)
    982          return TRUE;
    983  
<b>►   984      return !(*path == '\\' || (*path &amp;&amp; path[1] == ':'));</b>
    985  }
</pre>

**`dlls/kernelbase/path.c`**，函数 `PathIsRelativeA`，第 967–975 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/kernelbase/path.c#L967-L975)）。Wine 11.19 中完全相同（从第 967 行开始）。

<pre>
    967  BOOL WINAPI PathIsRelativeA(const char *path)
    968  {
    969      TRACE("%s\n", wine_dbgstr_a(path));
    970  
    971      if (!path || !*path || IsDBCSLeadByte(*path))
    972          return TRUE;
    973  
<b>►   974      return !(*path == '\\' || (*path &amp;&amp; path[1] == ':'));</b>
    975  }
</pre>

## 2. 触发条件

### 触发条件：第二个字符是冒号，第一个字符不是英文字母

| 输入 | Windows | Wine |
|---|---|---|
| `1:\a` | `TRUE`（相对路径） | **`FALSE`** |
| `.:a`、`_:x`、`[:x`、`::` | `TRUE` | **`FALSE`** |
| ` :x`（空格开头）、`é:a` | `TRUE` | **`FALSE`** |
| `z:x`、`Z:\x`、`\a` | `FALSE` | `FALSE`（一致） |

ANSI 版本测了 `1:\a`、`.:a`、`_:x`，结果相同。影响小。

## 3. 原因

第 984 行和第 974 行只看第二个字符是不是冒号，没有检查第一个字符。Windows 要求它是 `A`–`Z` 或 `a`–`z`。

## 4. 修复方案

- 增加检查：第一个字符是英文字母才算盘符。
- 同一个文件里已有 `is_drive_spec` 和 `is_drive_specA`，可以直接使用。注意它们用 `isalpha` 判断，要确认 `é` 不会被算进去。

## 5. 相关的 Wine bug 报告

没有找到（搜索过 `PathIsRelative`）。
