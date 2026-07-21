# 客户指导包（个人版）交付清单

## 交付说明

- 生成日期：2026-07-21
- 交付目录：`OKMX8MM传感器网关开发者指导-个人版`
- 压缩包：`OKMX8MM传感器网关开发者指导-个人版.zip`
- 面向对象：第一次接触本课题的研一学生
- 叙述身份：项目交付方以个人第一人称提供学习与开发指导
- 重写范围：`README.md`、`00-全部资料摘录与总结.md`、`给研一同学的项目理解与开发指导.md`
- 路径清理范围：`00-从这里开始.md`、`02-资料导航.md`、`05-源码阅读顺序.md`及 4 份 `examples` 操作文档，仅把本机绝对路径改成项目名或相对文件名
- 原样保留：其余 8 个专题文档、检查表和示例输出

旧版目录与旧版 RAR 未覆盖、未重命名、未删除。交付前依据冻结基线重新计算旧目录 18 个文件和旧 RAR 的 SHA-256，19/19 一致，结果为 `OLD_PACKAGE_UNCHANGED=PASS`。

## 内容与结构验证

- 个人版目录文件数：18
- ZIP 文件条目数：18，且保留顶层目录
- 严格 UTF-8 解码：通过
- Markdown 相对链接：通过
- 全量阅读记录：`DOC-001`～`DOC-208` 编号连续，共 208 条
- `来源文件：`记录：208 条
- 阅读总结中的绝对来源路径：0 条
- 整个个人版中的 Windows 本机绝对路径：0 条
- 示例 JSON 解析：通过
- MQTT payload 与同 sequence 的 Storage sample：完全一致
- CAN 示例：两帧，`0x300`/`0x301`，DLC 8，数据区各 16 个十六进制字符
- 私钥和明显明文凭据扫描：未发现
- 8 个未涉及重写和路径清理的附件与旧版逐文件 SHA-256 对比：8/8 一致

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
| `1dd9a3fce5d19979eb1c58dfed2eed293bd70ab1e72ec7310ee0b11044f5c9c2` | `00-从这里开始.md` |
| `3e6eb7d2820968134e49df936e6ee6353f7386c2858b096d3d0bb4e210ffd5a8` | `00-全部资料摘录与总结.md` |
| `5a84880e4ec481b75304e88e95771c270afbd75d35d69db9bc58831b624a6d1a` | `01-项目全景与数据流.md` |
| `b60b4815eea5497c63b1f3e9d5aad052dc070745a57823bb6c1da0bfd9645a71` | `02-资料导航.md` |
| `a76d0c25a3e4294393ed27c1dbf6c404bd14ea0c3b232446d29bfd72ee609c18` | `03-新手术语表.md` |
| `3fb7d301e74ce120ad8a04f574bc2804a906299aef4562b7ef4dbf62a84cedee` | `04-导师要求与当前完成度.md` |
| `e9c0c43bae18cb7933db7240a41b86f39aa9e20e678e5546b2a779f6bd9f7b3d` | `05-源码阅读顺序.md` |
| `39cab4f5dc0b399fcb78f463515d79af5f6b73e83968b5eb7787d330815e43ae` | `checklists/30分钟学习检查表.md` |
| `cefca6f6509a8c772c8ec52af97f1bb09459243d58bb47b1b13be96b6bce4a30` | `checklists/向导师汇报前检查表.md` |
| `def23fec4500ffc59ac4a2edd829bcf08ccf17f57485da2be9c4cb6db025290f` | `examples/01-第一次运行Demo.md` |
| `503eab2d3bcc4880ad9959b6e392c77eb6488fa8c626116b34b7684ed12ed64d` | `examples/02-跟踪一条传感器数据.md` |
| `ae0b7ef3cc958b950bf96eb327f24d69fe839e5c18b4135d840735b15a6e0118` | `examples/03-安全修改配置.md` |
| `c148b877b732f32950f46a6db3b4cc74f4231832dfe21c0c72c66589cf01525e` | `examples/04-重启与恢复.md` |
| `f41d23a3427e8a242b4e453046bc24c989ba85576f6b456d0e117335d35efbcf` | `examples/sample-output/can-trace.log` |
| `7abfd530a2453264f39812ab7b51acf60aa3ed79c4348ae0a2e2a7d53f89bb35` | `examples/sample-output/mqtt-outbox.jsonl` |
| `0521ae4bc33acd1599a54e03e01332777703081efffd17583bf46d992c078fbd` | `examples/sample-output/samples.jsonl` |
| `2bd15ad22cc6166671f4f402b1c58ba059307707a408c1dfc5c47b600fbdb990` | `README.md` |
| `da830b1fb0ecc099371e2999963fdae5cc4a94e11663da019f5bb02bd542cbf1` | `给研一同学的项目理解与开发指导.md` |

ZIP SHA-256：

```text
9e79f710a614dac922dd8f522d62f72aef4fd9935700ee2c41f6d3ca8950adcf
```
