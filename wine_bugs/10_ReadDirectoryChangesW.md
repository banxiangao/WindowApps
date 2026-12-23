# 新建文件时，目录监视多报一次"修改"

| | |
|---|---|
| 建议的英文标题 | server: Creating a file with CREATE_ALWAYS sends an extra FILE_ACTION_MODIFIED notification |
| 组件 | wineserver（影响 `ReadDirectoryChangesW`） |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`server/fd.c`**，函数 `open_fd`，第 1895–2087 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/server/fd.c#L1895-L2087)）。Wine 11.19 中这个函数的其他部分有改动，加粗的几行逻辑相同。

<pre>
   1895  struct fd *open_fd( struct fd *root, const char *name, struct unicode_str nt_name,
   1896                      mode_t *mode, unsigned int access, unsigned int sharing,
   1897                      unsigned int disposition, unsigned int options )
   1898  {
   1899      struct stat st;
   1900      struct closed_fd *closed_fd;
   1901      struct fd *fd;
   1902      int root_fd = -1;
   1903      char *path;
   1904  
   1905      if ((options &amp; FILE_DELETE_ON_CLOSE) &amp;&amp; !(access &amp; DELETE))
   1906      {
   1907          set_error( STATUS_INVALID_PARAMETER );
   1908          return NULL;
   1909      }
   1910  
   1911      if (!(fd = alloc_fd_object())) return NULL;
   1912  
   1913      fd-&gt;options = options;
   1914      if (!(closed_fd = mem_alloc( sizeof(*closed_fd) )))
   1915      {
   1916          release_object( fd );
   1917          return NULL;
   1918      }
   1919  
   1920      if (root)
   1921      {
   1922          if ((root_fd = get_unix_fd( root )) == -1) goto error;
   1923          if (fchdir( root_fd ) == -1)
   1924          {
   1925              file_set_error();
   1926              root_fd = -1;
   1927              goto error;
   1928          }
   1929      }
   1930  
   1931      if (options &amp; FILE_DIRECTORY_FILE)
   1932      {
   1933          switch (disposition)
   1934          {
   1935          case FILE_CREATE:
   1936          case FILE_OPEN_IF:
   1937              if (mkdir( name, *mode ) != -1) break;
   1938              if (errno == EEXIST &amp;&amp; disposition == FILE_OPEN_IF) break;
   1939              file_set_error();
   1940              goto error;
   1941          case FILE_OPEN:
   1942              break;
   1943          case FILE_SUPERSEDE:
   1944          case FILE_OVERWRITE:
   1945          case FILE_OVERWRITE_IF:
   1946              set_error( STATUS_INVALID_PARAMETER );
   1947              goto error;
   1948          }
   1949          fd-&gt;unix_fd = open( name, O_RDONLY | O_NONBLOCK, *mode );
   1950      }
   1951      else
   1952      {
   1953          switch (disposition)
   1954          {
   1955          case FILE_OPEN:
   1956              fd-&gt;unix_fd = open_file_or_dir( name, access, 0, *mode );
   1957              break;
   1958          case FILE_CREATE:
   1959              fd-&gt;unix_fd = open_file_or_dir( name, access, O_CREAT | O_EXCL, *mode );
   1960              break;
   1961          case FILE_OVERWRITE:
   1962              fd-&gt;unix_fd = open_file_or_dir( name, access | FILE_WRITE_DATA, 0, *mode );
   1963              break;
<b>►  1964          case FILE_OVERWRITE_IF:</b>
<b>►  1965              fd-&gt;unix_fd = open_file_or_dir( name, access | FILE_WRITE_DATA, O_CREAT, *mode );</b>
<b>►  1966              break;</b>
   1967          case FILE_OPEN_IF:
   1968          case FILE_SUPERSEDE:
   1969              fd-&gt;unix_fd = open_file_or_dir( name, access, O_CREAT, *mode );
   1970              break;
   1971          }
   1972      }
   1973  
   1974      if (fd-&gt;unix_fd == -1)
   1975      {
   1976          /* check for trailing slash on file path */
   1977          if ((errno == ENOENT || (errno == ENOTDIR &amp;&amp; !(options &amp; FILE_DIRECTORY_FILE))) &amp;&amp; name[strlen(name) - 1] == '/')
   1978              set_error( STATUS_OBJECT_NAME_INVALID );
   1979          else
   1980              file_set_error();
   1981          goto error;
   1982      }
   1983  
   1984      fd-&gt;nt_name = dup_nt_name( root, nt_name, &amp;fd-&gt;nt_namelen );
   1985      fd-&gt;unix_name = NULL;
   1986      fstat( fd-&gt;unix_fd, &amp;st );
   1987      *mode = st.st_mode;
   1988  
   1989      /* only bother with an inode for normal files and directories */
   1990      if (S_ISREG(st.st_mode) || S_ISDIR(st.st_mode))
   1991      {
   1992          unsigned int err;
   1993          struct inode *inode = get_inode( st.st_dev, st.st_ino, fd-&gt;unix_fd );
   1994  
   1995          if (!inode)
   1996          {
   1997              /* we can close the fd because there are no others open on the same file,
   1998               * otherwise we wouldn't have failed to allocate a new inode
   1999               */
   2000              goto error;
   2001          }
   2002  
   2003          if ((path = dup_fd_name( root, name )))
   2004          {
   2005              fd-&gt;unix_name = realpath( path, NULL );
   2006              free( path );
   2007          }
   2008  
   2009          closed_fd-&gt;unix_fd = fd-&gt;unix_fd;
   2010          closed_fd-&gt;unix_name = fd-&gt;unix_name;
   2011          closed_fd-&gt;disp_flags = 0;
   2012          fd-&gt;inode = inode;
   2013          fd-&gt;closed = closed_fd;
   2014          fd-&gt;cacheable = !inode-&gt;device-&gt;removable;
   2015          list_add_head( &amp;inode-&gt;open, &amp;fd-&gt;inode_entry );
   2016          closed_fd = NULL;
   2017  
   2018          /* check directory options */
   2019          if ((options &amp; FILE_DIRECTORY_FILE) &amp;&amp; !S_ISDIR(st.st_mode))
   2020          {
   2021              set_error( STATUS_NOT_A_DIRECTORY );
   2022              goto error;
   2023          }
   2024          if ((options &amp; FILE_NON_DIRECTORY_FILE) &amp;&amp; S_ISDIR(st.st_mode))
   2025          {
   2026              set_error( STATUS_FILE_IS_A_DIRECTORY );
   2027              goto error;
   2028          }
   2029          if ((err = check_sharing( fd, access, sharing, disposition, options )))
   2030          {
   2031              set_error( err );
   2032              goto error;
   2033          }
   2034  
   2035          /* can't unlink files if we don't have permission to access */
   2036          if ((options &amp; FILE_DELETE_ON_CLOSE) &amp;&amp;
   2037              (disposition == FILE_OPEN || disposition == FILE_OVERWRITE) &amp;&amp;
   2038              !(st.st_mode &amp; (S_IWUSR | S_IWGRP | S_IWOTH)))
   2039          {
   2040              set_error( STATUS_CANNOT_DELETE );
   2041              goto error;
   2042          }
   2043  
   2044          fd-&gt;closed-&gt;disp_flags = (options &amp; FILE_DELETE_ON_CLOSE) ? FILE_DISPOSITION_DELETE : 0;
   2045  
<b>►  2046          if (is_replace_file_disposition( disposition ))</b>
   2047          {
   2048              if (S_ISDIR(st.st_mode))
   2049              {
   2050                  set_error( STATUS_OBJECT_NAME_COLLISION );
   2051                  goto error;
   2052              }
<b>►  2053              ftruncate( fd-&gt;unix_fd, 0 );</b>
   2054          }
   2055      }
   2056      else  /* special file */
   2057      {
   2058          if (options &amp; FILE_DELETE_ON_CLOSE)  /* we can't unlink special files */
   2059          {
   2060              set_error( STATUS_INVALID_PARAMETER );
   2061              goto error;
   2062          }
   2063          free( closed_fd );
   2064          fd-&gt;cacheable = 1;
   2065      }
   2066  
   2067  #ifdef HAVE_POSIX_FADVISE
   2068      switch (options &amp; (FILE_SEQUENTIAL_ONLY | FILE_RANDOM_ACCESS))
   2069      {
   2070      case FILE_SEQUENTIAL_ONLY:
   2071          posix_fadvise( fd-&gt;unix_fd, 0, 0, POSIX_FADV_SEQUENTIAL );
   2072          break;
   2073      case FILE_RANDOM_ACCESS:
   2074          posix_fadvise( fd-&gt;unix_fd, 0, 0, POSIX_FADV_RANDOM );
   2075          break;
   2076      }
   2077  #endif
   2078  
   2079      if (root_fd != -1) fchdir( server_dir_fd ); /* go back to the server dir */
   2080      return fd;
   2081  
   2082  error:
   2083      release_object( fd );
   2084      free( closed_fd );
   2085      if (root_fd != -1) fchdir( server_dir_fd ); /* go back to the server dir */
   2086      return NULL;
   2087  }
</pre>

## 2. 触发条件

用 `ReadDirectoryChangesW` 监视一个目录，过滤器是 `FILE_NOTIFY_CHANGE_LAST_WRITE` 或 `FILE_NOTIFY_CHANGE_SIZE`，再用 `CREATE_ALWAYS` **新建**一个文件。表中是收到的"修改"次数，每种情况测 5 遍，结果相同；两种过滤器结果也相同。

### 触发条件 1：新建后不写入

| 打开方式 | Windows | Wine |
|---|---|---|
| `CREATE_ALWAYS` | 0 次 | **1 次** |
| `CREATE_NEW`、`OPEN_ALWAYS` | 0 次 | 0 次（一致） |

### 触发条件 2：新建后写入一次（间隔 60 毫秒）

| 打开方式 | Windows | Wine |
|---|---|---|
| `CREATE_ALWAYS` | 1 次 | **2 次** |
| `CREATE_NEW`、`OPEN_ALWAYS` | 1 次 | 1 次（一致） |

新建后立刻写入时，Linux 可能把两次通知合并，所以次数不稳定。C++ 的 `std::ofstream` 和 C 的 `fopen(…, "w")` 默认都用 `CREATE_ALWAYS`，很常见。Explorer++ 的 `FileSystemWatcherTest.ModifyItem` 因此失败。

## 3. 原因

文件打开之后，只要打开方式要求"替换原内容"，第 2053 行就把文件截断为 0，不管这个文件是不是刚刚新建的。新文件本来就是空的，但 Linux 仍然为这次截断发出"已修改"事件，wineserver 再把它转成 Windows 的通知。

## 4. 修复方案

- 只有文件**原来就存在**时才截断。
- 判断办法有两种：打开时先用"必须新建"的方式试一次，失败了再按已存在处理；或者截断前看文件大小，已经是 0 就跳过。
- 第二种更简单，但"原来就存在的空文件"也会少一次通知，要先在 Windows 上测清楚。
- 建议在 `dlls/kernel32/tests/change.c` 加上述两种触发。

## 5. 相关的 Wine bug 报告

没有找到（搜索过 `ReadDirectoryChanges`、`FILE_NOTIFY_CHANGE`、`FileSystemWatcher`）。
