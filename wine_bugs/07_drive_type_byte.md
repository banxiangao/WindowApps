# 驱动器 Shell 项的类型字节和 Windows 不同

| | |
|---|---|
| 建议的英文标题 | shell32: Drive items use type 0x23, Windows uses 0x2f |
| 组件 | shell32 |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/shell32/pidl.c`**，函数 `_ILCreateDrive`，第 1773–1793 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/shell32/pidl.c#L1773-L1793)）。Wine 11.19 中完全相同（从第 1773 行开始）。

<pre>
   1773  LPITEMIDLIST _ILCreateDrive(LPCWSTR lpszNew)
   1774  {
   1775      LPITEMIDLIST pidlOut;
   1776  
   1777      TRACE("(%s)\n",debugstr_w(lpszNew));
   1778  
<b>►  1779      pidlOut = _ILAlloc(PT_DRIVE, sizeof(DriveStruct));</b>
   1780      if (pidlOut)
   1781      {
   1782          LPSTR pszDest;
   1783  
   1784          pszDest = _ILGetTextPointer(pidlOut);
   1785          if (pszDest)
   1786          {
   1787              strcpy(pszDest, "x:\\");
   1788              pszDest[0]=towupper(lpszNew[0]);
   1789              TRACE("-- create Drive: %s\n", debugstr_a(pszDest));
   1790          }
   1791      }
   1792      return pidlOut;
   1793  }
</pre>

`PT_DRIVE` 在 `dlls/shell32/pidl.h` 第 91 行定义为 `0x23`；第 95 行另有 `PT_DRIVE1`，值是 `0x2F`。

## 2. 触发条件

### 触发条件：把 Windows 上保存的驱动器项和 Wine 生成的比较

| 内容 | Windows | Wine |
|---|---|---|
| `C:\` 对应的 Shell 项（第三个字节是类型） | `19 00 2f 43 3a 5c …` | `19 00 23 43 3a 5c …` |
| `C:\` 和一个类型为 `0x2f` 的 `C:\` 用 `CompareIDs` 比较 | 相等 | **不相等** |

程序常把 Shell 项存进配置文件或快捷方式。在 Windows 上保存、在 Wine 里读出时，同一个 `C:\` 会被判为不同的位置。Explorer++ 的 6 个 `*StorageTest.Load` 测试读的就是这样的数据。

## 3. 原因

第 1779 行生成驱动器项时用了 `PT_DRIVE`（`0x23`）。读取时 Wine 认识四种驱动器类型（`_ILIsDrive`），但比较时直接比较类型字节，所以 `0x23` 和 `0x2f` 不相等。

## 4. 修复方案

- 生成驱动器项时改用 `0x2f`，和现在的 Windows 一致。
- 继续认识 `0x23` 等旧值：以前的 Wine 可能已经保存过这样的项。
- 可以考虑比较时把几种驱动器类型当成同一种。但 Windows 自己并不这样：`0x2f` 和 `0x23` 的 `C:\` 在 Windows 上也不相等。

## 5. 相关的 Wine bug 报告

没有找到。
