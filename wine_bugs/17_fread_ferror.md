# 从只写的流读取时，没有设置错误标志

| | |
|---|---|
| 建议的英文标题 | msvcrt: Reading from a write-only stream doesn't set the error indicator |
| 组件 | msvcrt（`msvcrt.dll`、`ucrtbase.dll` 共用这份代码） |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/msvcrt/file.c`**，函数 `_fread_nolock`，第 4295–4369 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/msvcrt/file.c#L4295-L4369)）。Wine 11.19 中完全相同（从第 4295 行开始）。

<pre>
   4295  size_t CDECL _fread_nolock(void *ptr, size_t size, size_t nmemb, FILE* file)
   4296  {
   4297    size_t rcnt=size * nmemb;
   4298    size_t read=0;
   4299    size_t pread=0;
   4300  
   4301    if(!rcnt)
   4302          return 0;
   4303  
   4304    /* first buffered data */
   4305    if(file-&gt;_cnt&gt;0) {
   4306          int pcnt= (rcnt&gt;file-&gt;_cnt)? file-&gt;_cnt:rcnt;
   4307          memcpy(ptr, file-&gt;_ptr, pcnt);
   4308          file-&gt;_cnt -= pcnt;
   4309          file-&gt;_ptr += pcnt;
   4310          read += pcnt ;
   4311          rcnt -= pcnt ;
   4312          ptr = (char*)ptr + pcnt;
<b>►  4313    } else if(!(file-&gt;_flag &amp; _IOREAD )) {</b>
<b>►  4314          if(file-&gt;_flag &amp; _IORW) {</b>
<b>►  4315                  file-&gt;_flag |= _IOREAD;</b>
<b>►  4316          } else {</b>
<b>►  4317          return 0;</b>
<b>►  4318      }</b>
   4319    }
   4320  
   4321    if(rcnt&gt;0 &amp;&amp; !(file-&gt;_flag &amp; (MSVCRT__NOBUF | _IOMYBUF | MSVCRT__USERBUF)))
   4322        msvcrt_alloc_buffer(file);
   4323  
   4324    while(rcnt&gt;0)
   4325    {
   4326      int i;
   4327      if (!file-&gt;_cnt &amp;&amp; rcnt&lt;file-&gt;_bufsiz &amp;&amp; (file-&gt;_flag &amp; (_IOMYBUF | MSVCRT__USERBUF))) {
   4328        i = _read(file-&gt;_file, file-&gt;_base, file-&gt;_bufsiz);
   4329        file-&gt;_ptr = file-&gt;_base;
   4330        if (i != -1) {
   4331            file-&gt;_cnt = i;
   4332            if (i &gt; rcnt) i = rcnt;
   4333        }
   4334        /* If the buffer fill reaches eof but fread wouldn't, clear eof. */
   4335        if (i &gt; 0 &amp;&amp; i &lt; file-&gt;_cnt) {
   4336          get_ioinfo_nolock(file-&gt;_file)-&gt;wxflag &amp;= ~WX_ATEOF;
   4337          file-&gt;_flag &amp;= ~_IOEOF;
   4338        }
   4339        if (i &gt; 0) {
   4340          memcpy(ptr, file-&gt;_ptr, i);
   4341          file-&gt;_cnt -= i;
   4342          file-&gt;_ptr += i;
   4343        }
   4344      } else if (rcnt &gt; INT_MAX) {
   4345        i = _read(file-&gt;_file, ptr, INT_MAX);
   4346      } else if (rcnt &lt; (file-&gt;_bufsiz ? file-&gt;_bufsiz : MSVCRT_INTERNAL_BUFSIZ)) {
   4347        i = _read(file-&gt;_file, ptr, rcnt);
   4348      } else {
   4349        i = _read(file-&gt;_file, ptr, rcnt - rcnt % (file-&gt;_bufsiz ? file-&gt;_bufsiz : MSVCRT_INTERNAL_BUFSIZ));
   4350      }
   4351      pread += i;
   4352      rcnt -= i;
   4353      ptr = (char *)ptr+i;
   4354      /* expose feof condition in the flags
   4355       * MFC tests file-&gt;_flag for feof, and doesn't call feof())
   4356       */
   4357      if (get_ioinfo_nolock(file-&gt;_file)-&gt;wxflag &amp; WX_ATEOF)
   4358          file-&gt;_flag |= _IOEOF;
   4359      else if (i == -1)
   4360      {
   4361          file-&gt;_flag |= _IOERR;
   4362          pread = 0;
   4363          rcnt = 0;
   4364      }
   4365      if (i &lt; 1) break;
   4366    }
   4367    read+=pread;
   4368    return read / size;
   4369  }
</pre>

**`dlls/msvcrt/file.c`**，函数 `_filbuf`，第 3700–3739 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/msvcrt/file.c#L3700-L3739)）。Wine 11.19 中完全相同（从第 3700 行开始）。

<pre>
   3700  int CDECL _filbuf(FILE* file)
   3701  {
   3702      unsigned char c;
   3703  
   3704      if(file-&gt;_flag &amp; _IOSTRG)
   3705          return EOF;
   3706  
   3707      /* Allocate buffer if needed */
   3708      if(!(file-&gt;_flag &amp; (MSVCRT__NOBUF | _IOMYBUF | MSVCRT__USERBUF)))
   3709          msvcrt_alloc_buffer(file);
   3710  
<b>►  3711      if(!(file-&gt;_flag &amp; _IOREAD)) {</b>
<b>►  3712          if(file-&gt;_flag &amp; _IORW)</b>
<b>►  3713              file-&gt;_flag |= _IOREAD;</b>
<b>►  3714          else</b>
<b>►  3715              return EOF;</b>
<b>►  3716      }</b>
   3717  
   3718      if(!(file-&gt;_flag &amp; (MSVCRT__NOBUF | _IOMYBUF | MSVCRT__USERBUF))) {
   3719          int r;
   3720          if ((r = _read(file-&gt;_file,&amp;c,1)) != 1) {
   3721              file-&gt;_flag |= (r == 0) ? _IOEOF : _IOERR;
   3722              return EOF;
   3723          }
   3724  
   3725          return c;
   3726      } else {
   3727          file-&gt;_cnt = _read(file-&gt;_file, file-&gt;_base, file-&gt;_bufsiz);
   3728          if(file-&gt;_cnt&lt;=0) {
   3729              file-&gt;_flag |= (file-&gt;_cnt == 0) ? _IOEOF : _IOERR;
   3730              file-&gt;_cnt = 0;
   3731              return EOF;
   3732          }
   3733  
   3734          file-&gt;_cnt--;
   3735          file-&gt;_ptr = file-&gt;_base+1;
   3736          c = *(unsigned char *)file-&gt;_base;
   3737          return c;
   3738      }
   3739  }
</pre>

## 2. 触发条件

都是先用 `"w"` 打开文件，再从它读取。

### 触发条件 1：`fread`

| | Windows | Wine |
|---|---|---|
| `fread` 的返回值 | 0 | 0（一致） |
| 之后的 `ferror` | **非 0** | **0** |

### 触发条件 2：`fgetc`

| | Windows | Wine |
|---|---|---|
| `fgetc` 的返回值 | -1 | -1（一致） |
| 之后的 `ferror` | **非 0** | **0** |

后果：读取失败时，程序靠 `ferror` 区分"出错"和"读完了"。在 Wine 上会误以为没有出错。

## 3. 原因

两个函数发现流不可读时都直接返回，没有设置错误标志 `_IOERR`（第 4317 行、第 3715 行）。反过来，向只读的流写入时，Wine 会正确设置。

## 4. 修复方案

- 在这两处返回之前设置流的错误标志。
- 错误码 `errno` 应设为什么，要先在 Windows 上测。我们没有测 `errno`。
- `fgets`、`fgetwc` 等也经过 `_filbuf`，应会一起修好，建议在测试里确认。

## 5. 相关的 Wine bug 报告

没有找到相同的报告（搜索过 `fread`、`ferror`）。
