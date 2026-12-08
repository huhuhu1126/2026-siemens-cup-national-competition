# 2026 CIMC 西门子杯 · 国赛代码

## 项目概述

2026 年 CIMC（西门子杯）工业嵌入式系统开发赛项**国赛**（全国总决赛）的参赛代码。工程围绕 PT100 温度采集与控制，采用「应用程序 APP + 引导程序 BootLoader」双工程结构，支持 IAP 在线升级。

- 芯片目标：**GD32F4xx**（兆易创新，ARM Cortex-M4）
- 平台：**2025 CIMC IHD V04**
- 编译环境：**Keil MDK 5.36.0.0**
- 工程结构：`APP/` 应用 + `BootLoder/` 引导程序（IAP）

## 系统架构

```mermaid
flowchart LR
    BOOT["BootLoder<br/>引导程序"]
    APP["APP<br/>应用程序"]
    SYS["System_Init<br/>系统初始化"]
    USR["UsrFunction<br/>用户功能"]
    SAMPLE["sample 采样"]
    ALARM["alarm 报警"]
    PARAM["param 参数"]
    REPORT["report 上报"]
    SLEEP["sleep 休眠"]
    BOOT -->|"跳转运行"| APP
    APP --> SYS
    SYS --> USR
    USR --> SAMPLE
    USR --> ALARM
    USR --> PARAM
    USR --> REPORT
    USR --> SLEEP
```

## 目录结构

```mermaid
mindmap
  root((国赛 APP))
    APP
      User 主程序
      Function 业务
      Driver 驱动
      Protocol 协议
      Library GD32 库
      Startup 启动
      project Keil 工程
      system 系统配置
    BootLoder
      引导程序
      IAP 升级
    intro_txt 队伍与环境说明
```

## 功能模块（`APP/Function/`）

| 模块 | 功能 |
| --- | --- |
| `sample` | PT100 温度采样 |
| `alarm` | 报警处理 |
| `param` | 参数配置与存储 |
| `report` | 数据上报 |
| `sleep` | 低功耗休眠 |

## 构建与烧录

1. 安装 Keil MDK 5.36 与 GD32F4xx_DFP 支持包；
2. `APP/project/` 与 `BootLoder/project/` 下各有独立 Keil 工程，分别编译；
3. 先烧录 BootLoader，再通过 IAP 或仿真器烧录 APP。

## 参数调整入口

| 要改什么 | 位置 |
| --- | --- |
| 系统初始化 | `APP/User/` 中 `System_Init()` |
| 用户功能主流程 | `APP/User/` 中 `UsrFunction()` |
| 业务模块 | `APP/Function/*.c` |
| 通信协议 | `APP/Protocol/` |

## 相关文档

| 文档 | 内容 |
| --- | --- |
| `APP/intro.txt` | 队伍编号与开发环境说明 |
| `APP/Docs/` | 原理图与固件库资料 |

## 补充说明

- 队伍编号：**2026812995**
- PACK：CMSIS 5.8.0、GigaDevice `GD32F4xx_DFP`、`GorgonMeducer.perf_counter 2.3.3`
- 仓库仅包含源码，`Objects/`、`Listings/` 等编译产物已通过 `.gitignore` 排除。
