# CompareIDs 对没有时间信息的项仍然比较文件夹 / 文件类型

| | |
|---|---|
| 建议的英文标题 | shell32: IShellFolder::CompareIDs() shouldn't compare the folder/file type when one of the items has no time stamps |
| 组件 | shell32 |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/shell32/shlfolder.c`**，函数 `SHELL32_CompareIDs`，第 496–557 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/shell32/shlfolder.c#L496-L557)）。Wine 11.19 中完全相同（从第 492 行开始）。

<pre>
    496  HRESULT SHELL32_CompareIDs(IShellFolder2 *sf, LPARAM lParam, LPCITEMIDLIST pidl1,
    497          LPCITEMIDLIST pidl2)
    498  {
    499      int type1, type2;
    500      char szTemp1[MAX_PATH];
    501      char szTemp2[MAX_PATH];
    502      HRESULT nReturn;
    503      LPITEMIDLIST firstpidl, nextpidl1, nextpidl2;
    504      IShellFolder *psf;
    505  
    506      /* test for empty pidls */
    507      BOOL isEmpty1 = _ILIsDesktop (pidl1);
    508      BOOL isEmpty2 = _ILIsDesktop (pidl2);
    509  
    510      if (isEmpty1 &amp;&amp; isEmpty2)
    511          return MAKE_HRESULT( SEVERITY_SUCCESS, 0, 0 );
    512      if (isEmpty1)
    513          return MAKE_HRESULT( SEVERITY_SUCCESS, 0, (WORD)-1 );
    514      if (isEmpty2)
    515          return MAKE_HRESULT( SEVERITY_SUCCESS, 0, 1 );
    516  
<b>►   517      /* test for different types. Sort order is the PT_* constant */</b>
<b>►   518      type1 = _ILGetDataPointer (pidl1)-&gt;type;</b>
<b>►   519      type2 = _ILGetDataPointer (pidl2)-&gt;type;</b>
<b>►   520      if (type1 &lt; type2)</b>
<b>►   521          return MAKE_HRESULT( SEVERITY_SUCCESS, 0, (WORD)-1 );</b>
<b>►   522      else if (type1 &gt; type2)</b>
<b>►   523          return MAKE_HRESULT( SEVERITY_SUCCESS, 0, 1 );</b>
    524  
    525      /* test for name of pidl */
    526      _ILSimpleGetText (pidl1, szTemp1, MAX_PATH);
    527      _ILSimpleGetText (pidl2, szTemp2, MAX_PATH);
    528      nReturn = lstrcmpiA (szTemp1, szTemp2);
    529      if (nReturn &lt; 0)
    530          return MAKE_HRESULT( SEVERITY_SUCCESS, 0, (WORD)-1 );
    531      else if (nReturn &gt; 0)
    532          return MAKE_HRESULT( SEVERITY_SUCCESS, 0, 1 );
    533  
    534      /* test of complex pidls */
    535      firstpidl = ILCloneFirst (pidl1);
    536      nextpidl1 = ILGetNext (pidl1);
    537      nextpidl2 = ILGetNext (pidl2);
    538  
    539      /* optimizing: test special cases and bind not deeper */
    540      /* the deeper shellfolder would do the same */
    541      isEmpty1 = _ILIsDesktop (nextpidl1);
    542      isEmpty2 = _ILIsDesktop (nextpidl2);
    543  
    544      if (isEmpty1 &amp;&amp; isEmpty2) {
    545          nReturn = MAKE_HRESULT( SEVERITY_SUCCESS, 0, 0 );
    546      } else if (isEmpty1) {
    547          nReturn = MAKE_HRESULT( SEVERITY_SUCCESS, 0, (WORD)-1 );
    548      } else if (isEmpty2) {
    549          nReturn = MAKE_HRESULT( SEVERITY_SUCCESS, 0, 1 );
    550      /* optimizing end */
    551      } else if (SUCCEEDED(IShellFolder2_BindToObject(sf, firstpidl, NULL, &amp;IID_IShellFolder, (void **)&amp;psf))) {
    552          nReturn = IShellFolder_CompareIDs (psf, lParam, nextpidl1, nextpidl2);
    553          IShellFolder_Release (psf);
    554      }
    555      ILFree (firstpidl);
    556      return nReturn;
    557  }
</pre>

## 2. 触发条件

有些 Shell 项不访问磁盘就生成，里面没有时间和大小，Windows 不能确定它是文件夹还是文件。生成办法有两种：`SHSimpleIDListFromPath`；或者给 `SHParseDisplayName` 传一个 `IFileSystemBindData`，其中的时间为 0。

### 触发条件 1：同一个路径，一项是真实文件夹，另一项没有时间信息

步骤：建一个文件夹，取它的 Shell 项；删掉文件夹；对同一路径调用 `SHSimpleIDListFromPath`；比较两项。

| 比较的两项（路径相同） | Windows | Wine |
|---|---|---|
| 真实文件夹 / `SHSimpleIDListFromPath` 的结果 | 相等 | **不相等** |
| 真实文件夹 / 自己提供信息的文件，时间为 0 | 相等 | **不相等** |
| 真实文件 / 自己提供信息的文件夹，时间为 0 | 相等 | **不相等** |
| 真实文件夹 / 真实文件（先后存在） | 不相等 | 不相等（一致） |
| 自己提供信息的文件夹和文件，**都有**时间 | 不相等 | 不相等（一致） |

### 触发条件 2：排序时，一项没有时间信息

| 比较的两项 | Windows | Wine |
|---|---|---|
| 文件夹 `b` / 文件 `a`，至少一项没有时间 | `b` 在后（按名字） | `b` 在前（文件夹优先） |
| 文件夹 `b` / 文件 `a`，都有时间 | `b` 在前 | `b` 在前（一致） |

Explorer++ 的 `ShellEntryTest` 和 `FileSystemWatcherTest`（共 4 个测试）因此在 Wine 上失败。

## 3. 原因

第 517–523 行总是先比较类型字节，不同就直接返回。Windows 只在两项都有时间信息时才这样做；只要有一项没有，就只比较名字。
这条规则是从 22 组对比中归纳的，微软文档没有写。

## 4. 修复方案

- 比较类型之前，先看两项是不是都有最后修改时间。有一项为 0，就跳过类型比较，直接比较名字。
- **不要完全去掉类型比较**：两项都有时间信息时，Windows 也是文件夹在前。
- 只对普通的文件夹项和文件项这样处理；驱动器、特殊文件夹等仍按原来的办法比较。
- 建议把上面两张表加进 `dlls/shell32/tests/shlfolder.c`。

## 5. 相关的 Wine bug 报告

没有找到（搜索过 `CompareIDs`、`ILIsEqual`）。
