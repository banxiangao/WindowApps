# fclose 的返回值判断错误：写入失败时报成功，关闭成功时报失败

| | |
|---|---|
| 建议的英文标题 | msvcrt: fclose() returns 0 when flushing the buffer fails, and EOF because of an older stream error |
| 组件 | msvcrt（`msvcrt.dll`、`ucrtbase.dll` 及各版本 `msvcrXX.dll` 共用这份代码） |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/msvcrt/file.c`**，函数 `_fclose_nolock`，第 3654–3679 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/msvcrt/file.c#L3654-L3679)）。Wine 11.19 中完全相同（从第 3654 行开始）。

<pre>
   3654  int CDECL _fclose_nolock(FILE* file)
   3655  {
   3656    int r, flag;
   3657  
   3658    if (!MSVCRT_CHECK_PMT(file != NULL)) return EOF;
   3659  
   3660    if(!(file-&gt;_flag &amp; (_IOREAD | _IOWRT | _IORW)))
   3661    {
   3662        file-&gt;_flag = 0;
   3663        return EOF;
   3664    }
   3665  
<b>►  3666    flag = file-&gt;_flag;</b>
   3667    free(file-&gt;_tmpfname);
   3668    file-&gt;_tmpfname = NULL;
   3669    /* flush stdio buffers */
<b>►  3670    if(file-&gt;_flag &amp; _IOWRT)</b>
<b>►  3671        _fflush_nolock(file);</b>
   3672    if(file-&gt;_flag &amp; _IOMYBUF)
   3673        free(file-&gt;_base);
   3674  
   3675    r=_close(file-&gt;_file);
   3676    file-&gt;_flag = 0;
   3677  
<b>►  3678    return ((r == -1) || (flag &amp; _IOERR) ? EOF : 0);</b>
   3679  }
</pre>

## 2. 触发条件

### 触发条件 1：缓冲区里的数据在 fclose 时才写，而这次写入失败

步骤：打开一个可写的流，用 `fwrite` 写 3 个字节（留在缓冲区里），让后面的写入必然失败，再调用 `fclose`。

| 让写入失败的办法 | Windows | Wine |
|---|---|---|
| 流建在管道上，关闭前读的一端已经关掉 | `fclose` 返回 **-1** | 返回 **0** |
| 用 `_dup2` 把描述符换成只读文件的描述符 | 返回 **-1** | 返回 **0** |
| 写到 Linux 的 `/dev/full`（模拟磁盘已满，只能在 Wine 上测） | 无法测 | 返回 **0** |

后果：数据丢了，程序却得到"保存成功"。

### 触发条件 2：流上以前出过错，但关闭本身成功

步骤：用 `"r"` 打开文件，调用 `fwrite` 或 `fputc`（正确地失败，并设置错误标志），再调用 `fclose`。

| 情况 | Windows | Wine |
|---|---|---|
| 写只读的流，然后关闭 | `fclose` 返回 **0** | 返回 **-1** |
| 先调用 `fflush`（失败，返回 -1），再关闭 | 返回 **0** | 返回 **-1** |
| 写只读的流，先 `clearerr` 再关闭 | 返回 0 | 返回 0（一致） |

wxWidgets 的测试 `FileFunctions::Error` 因此在 Wine 上失败。

## 3. 原因

两种情况是同一个原因：`fclose` 用来决定返回值的是第 3666 行保存的**旧标志**。

- 旧标志在刷新缓冲区**之前**保存，所以里面有以前的错误（触发条件 2），却没有刚发生的错误（触发条件 1）。
- 第 3671 行刷新缓冲区的返回值没有使用。

## 4. 修复方案

- 保存刷新缓冲区的返回值；"刷新失败"或"关闭描述符失败"时返回 `EOF`，否则返回 0。
- 不再用流的错误标志决定返回值。
- 刷新失败时，仍要继续释放缓冲区并关闭描述符。
- 建议给 `dlls/msvcrt/tests/file.c` 加上述两类情况。用管道的办法在 Windows 和 Wine 上都能跑。

## 5. 相关的 Wine bug 报告

没有找到相同的报告（搜索过 `fclose`、`fclose return`、`disk full write`、`ferror`）。
