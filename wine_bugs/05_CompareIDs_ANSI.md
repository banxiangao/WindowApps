# 不同的中文、俄文文件名被判为同一个文件

| | |
|---|---|
| 建议的英文标题 | shell32: IShellFolder::CompareIDs() and ILIsEqual() treat different non-ANSI file names as equal |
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
<b>►   500      char szTemp1[MAX_PATH];</b>
<b>►   501      char szTemp2[MAX_PATH];</b>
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
    517      /* test for different types. Sort order is the PT_* constant */
    518      type1 = _ILGetDataPointer (pidl1)-&gt;type;
    519      type2 = _ILGetDataPointer (pidl2)-&gt;type;
    520      if (type1 &lt; type2)
    521          return MAKE_HRESULT( SEVERITY_SUCCESS, 0, (WORD)-1 );
    522      else if (type1 &gt; type2)
    523          return MAKE_HRESULT( SEVERITY_SUCCESS, 0, 1 );
    524  
    525      /* test for name of pidl */
<b>►   526      _ILSimpleGetText (pidl1, szTemp1, MAX_PATH);</b>
<b>►   527      _ILSimpleGetText (pidl2, szTemp2, MAX_PATH);</b>
<b>►   528      nReturn = lstrcmpiA (szTemp1, szTemp2);</b>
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

**`dlls/shell32/pidl.c`**，函数 `ILIsEqual`，第 474–513 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/shell32/pidl.c#L474-L513)）。Wine 11.19 中完全相同（从第 474 行开始）。

<pre>
    474  BOOL WINAPI ILIsEqual(LPCITEMIDLIST pidl1, LPCITEMIDLIST pidl2)
    475  {
<b>►   476      char    szData1[MAX_PATH];</b>
<b>►   477      char    szData2[MAX_PATH];</b>
    478  
    479      LPCITEMIDLIST pidltemp1 = pidl1;
    480      LPCITEMIDLIST pidltemp2 = pidl2;
    481  
    482      TRACE("pidl1=%p pidl2=%p\n",pidl1, pidl2);
    483  
    484      /*
    485       * Explorer reads from registry directly (StreamMRU),
    486       * so we can only check here
    487       */
    488      if (!pcheck(pidl1) || !pcheck (pidl2))
    489          return FALSE;
    490  
    491      pdump (pidl1);
    492      pdump (pidl2);
    493  
    494      if (!pidl1 || !pidl2)
    495          return FALSE;
    496  
    497      while (pidltemp1-&gt;mkid.cb &amp;&amp; pidltemp2-&gt;mkid.cb)
    498      {
<b>►   499          _ILSimpleGetText(pidltemp1, szData1, MAX_PATH);</b>
<b>►   500          _ILSimpleGetText(pidltemp2, szData2, MAX_PATH);</b>
    501  
<b>►   502          if (lstrcmpiA( szData1, szData2 ))</b>
    503              return FALSE;
    504  
    505          pidltemp1 = ILGetNext(pidltemp1);
    506          pidltemp2 = ILGetNext(pidltemp2);
    507      }
    508  
    509      if (!pidltemp1-&gt;mkid.cb &amp;&amp; !pidltemp2-&gt;mkid.cb)
    510          return TRUE;
    511  
    512      return FALSE;
    513  }
</pre>

两者都用下面这个函数取名字：

**`dlls/shell32/pidl.c`**，函数 `_ILSimpleGetText`，第 1956–2019 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/shell32/pidl.c#L1956-L2019)）。Wine 11.19 中完全相同（从第 1956 行开始）。

<pre>
   1956  DWORD _ILSimpleGetText (LPCITEMIDLIST pidl, LPSTR szOut, UINT uOutSize)
   1957  {
   1958      DWORD        dwReturn=0;
   1959      LPSTR        szSrc;
   1960      LPWSTR       szSrcW;
   1961      GUID const * riid;
   1962      char szTemp[MAX_PATH];
   1963  
   1964      TRACE("(%p %p %x)\n",pidl,szOut,uOutSize);
   1965  
   1966      if (!pidl)
   1967          return 0;
   1968  
   1969      if (szOut)
   1970          *szOut = 0;
   1971  
   1972      if (_ILIsDesktop(pidl))
   1973      {
   1974          /* desktop */
   1975          if (HCR_GetClassNameA(&amp;CLSID_ShellDesktop, szTemp, MAX_PATH))
   1976          {
   1977              if (szOut)
   1978                  lstrcpynA(szOut, szTemp, uOutSize);
   1979  
   1980              dwReturn = strlen (szTemp);
   1981          }
   1982      }
<b>►  1983      else if (( szSrc = _ILGetTextPointer(pidl) ))</b>
   1984      {
   1985          /* filesystem */
   1986          if (szOut)
<b>►  1987              lstrcpynA(szOut, szSrc, uOutSize);</b>
   1988  
   1989          dwReturn = strlen(szSrc);
   1990      }
   1991      else if (( szSrcW = _ILGetTextPointerW(pidl) ))
   1992      {
   1993          /* unicode filesystem */
<b>►  1994          WideCharToMultiByte(CP_ACP,0,szSrcW, -1, szTemp, MAX_PATH, NULL, NULL);</b>
   1995  
   1996          if (szOut)
   1997              lstrcpynA(szOut, szTemp, uOutSize);
   1998  
   1999          dwReturn = strlen (szTemp);
   2000      }
   2001      else if (( riid = _ILGetGUIDPointer(pidl) ))
   2002      {
   2003          /* special folder */
   2004          if ( HCR_GetClassNameA(riid, szTemp, MAX_PATH) )
   2005          {
   2006              if (szOut)
   2007                  lstrcpynA(szOut, szTemp, uOutSize);
   2008  
   2009              dwReturn = strlen (szTemp);
   2010          }
   2011      }
   2012      else
   2013      {
   2014          ERR("-- no text\n");
   2015      }
   2016  
   2017      TRACE("-- (%p=%s 0x%08lx)\n",szOut,debugstr_a(szOut),dwReturn);
   2018      return dwReturn;
   2019  }
</pre>

## 2. 触发条件

### 触发条件 1：`IShellFolder::CompareIDs`

条件：两个文件名长度相同，不同之处都不在当前 ANSI 代码页里。下面是在代码页 1252（英文系统）上，用**真实创建的文件**测的：

| 两个文件 | Windows | Wine |
|---|---|---|
| `日本` 和 `中国` | 不相等 | **相等** |
| `аб` 和 `вг`（俄文） | 不相等 | **相等** |
| `日本` 和 `日本語` | 不相等 | 不相等（长度不同，一致） |
| `x` 和 `y` | 不相等 | 不相等（一致） |

### 触发条件 2：`ILIsEqual`

同样的文件，同样的结果：

| 两个文件 | Windows | Wine |
|---|---|---|
| `日本` 和 `中国` | `FALSE` | **`TRUE`** |
| `аб` 和 `вг` | `FALSE` | **`TRUE`** |

后果：文件管理器会把两个文件当成同一个，例如选中、刷新或查找时找错文件。

## 3. 原因

- 比较前，名字被转成 ANSI 编码。代码页里没有的字符都变成 `?`，所以 `日本` 和 `中国` 都成了 `??`。
- Shell 项里其实存了两份名字：ANSI 短名字和完整的 Unicode 名字。`_ILSimpleGetText` 先用 ANSI 那一份。

## 4. 修复方案

- 比较时改用 Unicode 名字。`pidl.c` 里已有取 Unicode 名字的函数 `_ILSimpleGetTextW`，再用 Unicode 的不区分大小写比较。
- `ILIsEqual`、`ILIsParent`、`ILFindChild` 都用同一种 ANSI 比较，应一起改。后两个只读了源码，没有测。
- 注意旧数据：某些 Shell 项可能没有 Unicode 名字，或者来自新版 Windows、扩展块更长，Wine 取不到里面的 Unicode 名字。取不到时要退回 ANSI 名字。
- 建议在 `dlls/shell32/tests/` 加两个非 ANSI 文件名的比较。

## 5. 相关的 Wine bug 报告

没有找到（搜索过 `CompareIDs`、`ILIsEqual`）。
