# 新手学习包清单

## 用途

本清单把仓库外的新手资料包与 Git 历史绑定，便于验证文件是否被误改，并为后续更新提供回滚依据。

- 学习包位置：`D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料`
- 对应 Git 分支：`feature/sensor-gateway-demo`
- Windows Demo 已验证基线：`c3bbec3`
- 学习包设计提交：`f1c6250`
- 学习包实施计划提交：`e8a32d9`
- 生成日期：2026-07-19
- 文件数量：16

学习包是面向新手的 Windows 侧说明、练习和脱敏样例。它没有操作虚拟机、Linux、开发板、真实传感器、MQTT Broker 或矿车 CAN 总线，也不能替代实机验收。

## 文件与 SHA-256

以下路径均相对于学习包根目录。

| 文件 | SHA-256 |
| --- | --- |
| `00-从这里开始.md` | `5880b0ef9a5aaf0228566218ace4335b96eb33d9e70e0751031fb0edf581f337` |
| `01-项目全景与数据流.md` | `5a84880e4ec481b75304e88e95771c270afbd75d35d69db9bc58831b624a6d1a` |
| `02-资料导航.md` | `65ca54c1c4f2a4e561dd9db0c3697960bd977938a9666257ec8d087d462762e7` |
| `03-新手术语表.md` | `a76d0c25a3e4294393ed27c1dbf6c404bd14ea0c3b232446d29bfd72ee609c18` |
| `04-导师要求与当前完成度.md` | `3fb7d301e74ce120ad8a04f574bc2804a906299aef4562b7ef4dbf62a84cedee` |
| `05-源码阅读顺序.md` | `1b0fb2ade84c5ba78254d70f29d83bc0390fd652ddbd90af93a8b7cb73372222` |
| `checklists\30分钟学习检查表.md` | `39cab4f5dc0b399fcb78f463515d79af5f6b73e83968b5eb7787d330815e43ae` |
| `checklists\向导师汇报前检查表.md` | `cefca6f6509a8c772c8ec52af97f1bb09459243d58bb47b1b13be96b6bce4a30` |
| `examples\01-第一次运行Demo.md` | `2fedc85f80afc31670c2856d456ba6d085032f8e92095678c7d2bffb4d45ed35` |
| `examples\02-跟踪一条传感器数据.md` | `f7b7c580a3047013c4c98909d32aed2a34a9238c52d8b399d78466bdb61c1a8a` |
| `examples\03-安全修改配置.md` | `19388085256d2d32e22f2f92fcacdf37264ff6822d5c0c09ca794b5090c2bb8f` |
| `examples\04-重启与恢复.md` | `f9f4e2a14bf6ad9567f322798619edf81c3a44ecf0a3f0f0ea9ab9fc280a5ad4` |
| `examples\sample-output\can-trace.log` | `f41d23a3427e8a242b4e453046bc24c989ba85576f6b456d0e117335d35efbcf` |
| `examples\sample-output\mqtt-outbox.jsonl` | `7abfd530a2453264f39812ab7b51acf60aa3ed79c4348ae0a2e2a7d53f89bb35` |
| `examples\sample-output\samples.jsonl` | `0521ae4bc33acd1599a54e03e01332777703081efffd17583bf46d992c078fbd` |
| `README.md` | `fa1fc2734fb129414d6a6918ab61a5ec3ebc741c8206002ff0b0bc185bd024d0` |

## 已执行验证

- 16 个预期文件存在且没有额外文件。
- 16 个文件均为非空、有效 UTF-8。
- 13 篇 Markdown 中的 31 个相对链接均可解析。
- 文档中的 21 个绝对本地路径引用均存在。
- `samples.jsonl` 与 `mqtt-outbox.jsonl` 可解析，MQTT payload 与 Storage sample 一致。
- `can-trace.log` 包含 `0x300`、`0x301` 两帧，DLC 均为 8，data 均为 16 位十六进制字符。
- MQTT topic 使用 `<redacted-serial>`，配置练习只使用 `BEGINNER01`、`RESTART01` 教学编号，未写入真实凭据。

## 后续更新流程

1. 先从 Git 确认当前分支和提交，避免在错误版本上修改。
2. 只修改 `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料` 内需要更新的文件。
3. 重新检查文件数量、Markdown 链接、绝对路径、JSON、CAN 格式和敏感信息。
4. 对全部 16 个文件重新运行 `Get-FileHash -Algorithm SHA256`。
5. 更新本清单中的哈希、验证结论和日期。
6. 将本清单作为 Git 提交内容，推送到 `feature/sensor-gateway-demo` 或为新阶段创建明确命名的分支。
7. 如果修改涉及真实传感器、SD/TF 卡、MQTT 或 CAN 参数，在导师确认协议后同步更新 `docs/protocol.md`、`docs/wiring.md` 和 `docs/acceptance-checklist.md`。

## 回滚说明

- 代码与原有文档可通过 Git 提交或 `windows-demo-verified-20260719` tag 回看。
- 学习包本身位于仓库外，Git 不直接保存其文件内容；本清单保存的是完整文件列表和哈希证据。
- 如果需要让 Git 直接恢复学习包，下一阶段可在用户确认后把它迁入仓库的 `docs/onboarding/`，或单独初始化为一个资料仓库。
