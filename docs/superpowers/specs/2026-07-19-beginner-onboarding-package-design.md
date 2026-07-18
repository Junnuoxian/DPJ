# OKMX8MM Sensor Gateway 新手学习包设计

## 目标与读者

为第一次接触嵌入式 Linux、传感器、MQTT 和 CAN 的学习者创建一套可在 30～60 分钟内建立项目全貌的中文材料。学习包不要求读者预先理解 CMake、JSONL、CRC 或 SocketCAN；先通过 Windows Demo 看到结果，再解释概念和源码。

交付目录固定为：

`D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料`

正式源码与持续更新文档仍以 `D:\BaiduNetdiskDownload\别人的\我的资源\项目一\OKMX8MM-Sensor-Gateway` 和 GitHub 分支 `Junnuoxian/DPJ:feature/sensor-gateway-demo` 为唯一真值。学习包通过明确链接引用它们，不复制一套会逐渐过期的源码树。

## 教学方式

采用“任务驱动 + 分层阅读”：

1. 先用一页内容说明项目要解决什么问题和当前完成边界。
2. 运行 5 周期 Windows Demo，认识 5 条存储、5 条 MQTT 和 10 条 CAN 输出。
3. 跟踪一条 sample 在 ADC、Storage、MQTT、CAN 四个模块中的流转。
4. 修改无风险配置并观察结果，建立配置与行为之间的联系。
5. 运行两次 Demo，理解 sequence、强游标和持久 pending log。
6. 最后再按需进入开发者、协议、接线和部署文档。

每个示例必须包含：学习目标、前置条件、精确命令、预期输出、产物解释、对应源码、常见错误、验证边界和恢复方法。命令仅在 Windows 项目目录运行，不启动 VM、Linux、QEMU、开发板或真实外设。

## 目录结构

```text
OKMX8MM-Sensor-Gateway-新手资料/
├─ README.md
├─ 00-从这里开始.md
├─ 01-项目全景与数据流.md
├─ 02-资料导航.md
├─ 03-新手术语表.md
├─ 04-导师要求与当前完成度.md
├─ 05-源码阅读顺序.md
├─ examples/
│  ├─ 01-第一次运行Demo.md
│  ├─ 02-跟踪一条传感器数据.md
│  ├─ 03-安全修改配置.md
│  ├─ 04-重启与恢复.md
│  └─ sample-output/
│     ├─ samples.jsonl
│     ├─ mqtt-outbox.jsonl
│     └─ can-trace.log
└─ checklists/
   ├─ 30分钟学习检查表.md
   └─ 向导师汇报前检查表.md
```

## 内容边界

### 必须讲清楚

- 导师目标是“传感器采集 → SD/TF 持久化 → MQTT 云端 → CAN 矿车”。
- 当前 Windows Demo 使用确定性传感器 mock、文件存储、MQTT durable pending log 和 CAN trace，不是实机网络或总线通信。
- Storage 必须先成功，MQTT 与 CAN 分支互相隔离；5 周期的正常结果是 5/5/10，三类错误为 0。
- MQTT 的 QoS 1 是记录语义；真实 Broker TLS、PUBACK 和重发 worker 尚未实测。
- `0x300` 和 `0x301` 是当前 CAN 默认帧，最终仍需矿车 DBC/信号表确认。
- 真实传感器寄存器表、TF 挂载点、Broker 账号、CAN 硬件和 Linux/板端权限是下一阶段输入。

### 不在学习包中执行

- 不启动或修改虚拟机、Linux、QEMU、开发板。
- 不连接真实 MQTT Broker、CAN 总线、RS485 传感器或 TF 卡。
- 不教授与本项目无关的完整 C 语言课程。
- 不把参考项目中的 RT-Thread、HAL 或旧 MQTT 代码重新复制进当前工程。

## 资料整理规则

`02-资料导航.md` 将材料分为四类，并说明“什么时候看、解决什么问题、哪些内容暂时不要执行”：

1. 当前工程的 README、开发者、协议、构建、接线、验收与验证报告。
2. 飞凌 OKMX8MM-C Linux 6.1.36 本地资料目录和用户提供的语雀入口。
3. `China-STM32F407-ATK-EXPLORER` 参考工程。
4. `data-collector-1` 参考工程与 `reference-manifest.md` 的迁移清单。

所有本地链接使用绝对路径，GitHub 使用可点击 HTTPS 链接。学习包明确标注“源文档是唯一真值”，避免读者修改整理副本后误认为改了正式项目。

## 示例数据规则

`sample-output` 只放 1 个脱敏 sample 的最小示例：

- JSON 字段和顺序必须与当前 codec 一致。
- topic 中设备序列使用 `<redacted-serial>`，不得包含真实账号、密码、Token 或设备 SN。
- CAN 示例必须包含同一 sequence 的 `0x300` 和 `0x301` 两行，并解释 6 个通道如何分布。
- 示例顶部说明它是静态教学样本，实际运行数据以 `runtime-data` 为准。

## 验证标准

1. 新手只读 `README.md` 和 `00-从这里开始.md` 就能回答项目目标、当前已做和未做内容。
2. 四个示例中的命令可在正式项目目录逐条执行，路径含中文时仍可运行。
3. 第一次运行示例能够得到 12/12 CTest 和 5/5/10 摘要。
4. 每个链接指向存在的本地文件/目录或明确的 GitHub/语雀地址。
5. 示例 JSON 可解析，CAN 示例同时包含 `0x300`、`0x301`，且不含真实凭据。
6. 学习检查表能让读者在 30 分钟后自测，而导师汇报检查表明确区分 Windows 证据与实板欠缺项。

## 后续更新方式

当正式项目的模块、测试数量、协议或板端状态变化时，先更新正式项目文档，再同步学习包中的数字、链接和示例。学习包首页记录其对应的 Git commit，便于判断材料是否过期。
