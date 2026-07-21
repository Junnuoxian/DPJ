# 客户指导包（个人版）交付清单

## 交付说明

- 生成日期：2026-07-21
- 交付目录：`OKMX8MM传感器网关开发者指导-个人版`
- 压缩包：`OKMX8MM传感器网关开发者指导-个人版.zip`
- 面向对象：第一次接触本课题的研一学生
- 叙述身份：项目交付方以个人第一人称提供学习与开发指导
- 重写范围：`README.md`、`00-全部资料摘录与总结.md`、`给研一同学的项目理解与开发指导.md`
- 原样保留：其余 15 个专题文档、练习、检查表和示例输出

旧版目录与旧版 RAR 未覆盖、未重命名、未删除。交付前依据冻结基线重新计算旧目录 18 个文件和旧 RAR 的 SHA-256，19/19 一致，结果为 `OLD_PACKAGE_UNCHANGED=PASS`。

## 内容与结构验证

- 个人版目录文件数：18
- ZIP 文件条目数：18，且保留顶层目录
- 严格 UTF-8 解码：通过
- Markdown 相对链接：通过
- 全量阅读记录：`DOC-001`～`DOC-208` 编号连续，共 208 条
- `来源文件：`记录：208 条
- 阅读总结中的绝对来源路径：0 条
- 示例 JSON 解析：通过
- MQTT payload 与同 sequence 的 Storage sample：完全一致
- CAN 示例：两帧，`0x300`/`0x301`，DLC 8，数据区各 16 个十六进制字符
- 私钥和明显明文凭据扫描：未发现
- 15 个原样附件与旧版逐文件 SHA-256 对比：15/15 一致

## 项目验证

在 `feature/sensor-gateway-demo` 分支执行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\check-deliverables.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-windows.ps1 -Test
```

结果：

- 交付物检查：16 个模块、7 份项目文档，通过。
- Windows 构建：通过。
- CTest：12/12 通过，0 failed。

这组验证证明 Windows mock/file Demo 的软件流程，不等于真实传感器、TF/SD 卡、MQTT Broker、SocketCAN 或矿车节点已经实测。

## 个人版文件 SHA-256

| SHA-256 | 相对文件名 |
| --- | --- |
| `5880b0ef9a5aaf0228566218ace4335b96eb33d9e70e0751031fb0edf581f337` | `00-从这里开始.md` |
| `3e6eb7d2820968134e49df936e6ee6353f7386c2858b096d3d0bb4e210ffd5a8` | `00-全部资料摘录与总结.md` |
| `5a84880e4ec481b75304e88e95771c270afbd75d35d69db9bc58831b624a6d1a` | `01-项目全景与数据流.md` |
| `65ca54c1c4f2a4e561dd9db0c3697960bd977938a9666257ec8d087d462762e7` | `02-资料导航.md` |
| `a76d0c25a3e4294393ed27c1dbf6c404bd14ea0c3b232446d29bfd72ee609c18` | `03-新手术语表.md` |
| `3fb7d301e74ce120ad8a04f574bc2804a906299aef4562b7ef4dbf62a84cedee` | `04-导师要求与当前完成度.md` |
| `1b0fb2ade84c5ba78254d70f29d83bc0390fd652ddbd90af93a8b7cb73372222` | `05-源码阅读顺序.md` |
| `39cab4f5dc0b399fcb78f463515d79af5f6b73e83968b5eb7787d330815e43ae` | `checklists/30分钟学习检查表.md` |
| `cefca6f6509a8c772c8ec52af97f1bb09459243d58bb47b1b13be96b6bce4a30` | `checklists/向导师汇报前检查表.md` |
| `2fedc85f80afc31670c2856d456ba6d085032f8e92095678c7d2bffb4d45ed35` | `examples/01-第一次运行Demo.md` |
| `f7b7c580a3047013c4c98909d32aed2a34a9238c52d8b399d78466bdb61c1a8a` | `examples/02-跟踪一条传感器数据.md` |
| `19388085256d2d32e22f2f92fcacdf37264ff6822d5c0c09ca794b5090c2bb8f` | `examples/03-安全修改配置.md` |
| `f9f4e2a14bf6ad9567f322798619edf81c3a44ecf0a3f0f0ea9ab9fc280a5ad4` | `examples/04-重启与恢复.md` |
| `f41d23a3427e8a242b4e453046bc24c989ba85576f6b456d0e117335d35efbcf` | `examples/sample-output/can-trace.log` |
| `7abfd530a2453264f39812ab7b51acf60aa3ed79c4348ae0a2e2a7d53f89bb35` | `examples/sample-output/mqtt-outbox.jsonl` |
| `0521ae4bc33acd1599a54e03e01332777703081efffd17583bf46d992c078fbd` | `examples/sample-output/samples.jsonl` |
| `2bd15ad22cc6166671f4f402b1c58ba059307707a408c1dfc5c47b600fbdb990` | `README.md` |
| `da830b1fb0ecc099371e2999963fdae5cc4a94e11663da019f5bb02bd542cbf1` | `给研一同学的项目理解与开发指导.md` |

ZIP SHA-256：

```text
9fa08e3dd332495b5bc2e1304890785e8cbb8a370d9e616f8e579189c3b005fa
```
