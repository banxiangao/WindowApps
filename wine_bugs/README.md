# Wine 的 bug：每个一份文档（2026-12-23）

共 23 个。收录条件：函数在 Wine 里**已经实现**，但结果和 Windows 不同，并且原因在 Wine 自己的代码里。
每份文档有五部分：完整的函数源码（受影响的行加粗并带 ►）、触发条件、原因、修复方案（只讲办法，不含代码）、已有的 Wine bug 报告。

- **怎么测的**：同一个 `.exe` 分别在 Windows（GitHub Actions `windows-latest`）和 Wine 上运行。每个 bug 都用后来单独写的第二个程序重测过；只有 07 用的是第一个程序的结果。
- **版本**：Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译）。源码和行号来自 12.0-rc3。

英文版在 `en/`，是纯文本，可以直接贴到 Bugzilla：文件开头写着标题、组件和版本，横线下面是正文。里面只列受影响的几行代码，并附完整函数的链接。

## 清单

| 中文 | 英文 | 影响 | 问题 | 已有报告 |
|---|---|---|---|---|
| [01](01_fclose.md) | [01](en/01_fclose.txt) | 高 | `fclose` 写入失败时报成功，数据丢失 | 无 |
| [03](03_PathCanonicalizeW_wrong_path.md) | [03](en/03_PathCanonicalizeW_wrong_path.txt) | 高 | `PathCanonicalizeW` 把 `..notes` 这样的合法文件名改成另一个路径 | **58129（同一个）**、60844 |
| [04](04_PathAllocCanonicalize.md) | [04](en/04_PathAllocCanonicalize.txt) | 高 | `PathCchCanonicalizeEx` 丢掉盘符后面的目录名 | 无 |
| [05](05_CompareIDs_ANSI.md) | [05](en/05_CompareIDs_ANSI.txt) | 高 | 不同的中文、俄文文件名被判为同一个文件 | 无 |
| [06](06_CompareIDs_type.md) | [06](en/06_CompareIDs_type.txt) | 中 | 比较 Shell 项时，没有时间信息的项仍比较类型 | 无 |
| [07](07_drive_type_byte.md) | [07](en/07_drive_type_byte.txt) | 中 | 驱动器 Shell 项的类型字节和 Windows 不同 | 无 |
| [08](08_TCM_GETITEMRECT.md) | [08](en/08_TCM_GETITEMRECT.txt) | 中 | 标签看不见时，`TCM_GETITEMRECT` 返回失败 | 无 |
| [09](09_ExpandEnvironmentStrings.md) | [09](en/09_ExpandEnvironmentStrings.txt) | 中 | 前面有单独的 `%` 时，后面的环境变量不展开 | 无 |
| [10](10_ReadDirectoryChangesW.md) | [10](en/10_ReadDirectoryChangesW.txt) | 中 | 新建文件时，目录监视多报一次"修改" | 无 |
| [11](11_GetKeyNameText.md) | [11](en/11_GetKeyNameText.txt) | 中 | 键名是 X11 的名字，或者为空 | **41578（很可能同一个）**、10549（已关闭） |
| [12](12_MapVirtualKey.md) | [12](en/12_MapVirtualKey.txt) | 中 | 小键盘的键转换后得到 0 | 60476（只有触发条件 3 相关） |
| [13](13_ParseURL_file.md) | [13](en/13_ParseURL_file.txt) | 中 | `file:` 网址的后半部分多了斜杠 | 无 |
| [14](14_ParseURLW_scheme.md) | [14](en/14_ParseURLW_scheme.txt) | 低 | 协议名可以含有 `é` | 无 |
| [15](15_PathIsRelative.md) | [15](en/15_PathIsRelative.txt) | 低 | `1:\a` 被当成有盘符 | 无 |
| [16](16_PathCreateFromUrl.md) | [16](en/16_PathCreateFromUrl.txt) | 低 | 以 `..` 结尾的网址少一个反斜杠 | 无 |
| [17](17_fread_ferror.md) | [17](en/17_fread_ferror.txt) | 低 | 读只写的流时，不设置错误标志 | 无 |
| [18](18_LVM_HITTEST.md) | [18](en/18_LVM_HITTEST.txt) | 中 | ListView 一行最左边 4 像素点不中 | 无 |
| [19](19_ListView_return_key.md) | [19](en/19_ListView_return_key.txt) | 中 | ListView 没有焦点项时，按回车没反应 | 无 |
| [20](20_LVM_GETHEADER.md) | [20](en/20_LVM_GETHEADER.txt) | 中 | 新版 ListView 不可见时没有表头 | 无（Wine 自己的测试已标出） |
| [21](21_TVM_HITTEST.md) | [21](en/21_TVM_HITTEST.txt) | 中 | TreeView 文字右边 4 像素点不中 | 无 |
| [22](22_TVM_SETINSERTMARK.md) | [22](en/22_TVM_SETINSERTMARK.txt) | 中 | TreeView 的插入标记取消不掉 | 无 |
| [23](23_TreeView_margin.md) | [23](en/23_TreeView_margin.txt) | 低 | 新版 TreeView 左边少 3 像素空白 | 47028（可能相关） |
| [24](24_TVM_SETITEM_expanded.md) | [24](en/24_TVM_SETITEM_expanded.txt) | 低 | TreeView 节点没有子节点了，仍是展开状态 | 56431（可能相关） |

"影响"是估计：高 = 丢数据或指向错误的文件；中 = 程序或测试的结果会错；低 = 少见的输入，或只是外观不同。

## 上报前请注意

- **03 不要新开报告。** 请补充到 58129，那里已经有人在修。**11** 建议补充到 41578。
- **不要提交任何 AI 写的代码。** Wine 的规定不接受。本仓库里的程序是用 AI 工具写的，不要附在报告里，也不要链接。上报时请说明分析用过 AI 工具。
- 上报用英文版（`en/`）。中文版里的加粗在 Bugzilla 不会显示。

## 没有收录的

| 内容 | 原因 |
|---|---|
| `LVM_SETINSERTMARK`、`SHGetStockIconInfo` 的 `SHGSI_SYSICONINDEX` | 没有实现 |
| `CompareIDs` 按列排序、文件夹的拖放目标、`ParseURL` 的 `search-ms:` | 功能不完整 |
| `SHParseDisplayName` 接受非法字符（调用者自己提供文件信息时） | 缺少检查，函数的注释里也写着没有完成 |
| `SysSetRedraw` 属性、系统错误的文字、`SetFileTime` 的创建时间、转小写的数据、`RegGetValueW` | 不是 Wine 的 bug |


## 源码的许可证

文档中引用的源码来自 [Wine](https://www.winehq.org/) 12.0-rc3，版权归 Wine 的作者所有，许可证是 LGPL 2.1 或更新版本，不适用本仓库的许可证。
