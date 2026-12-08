# 2026 CIMC 西门子杯 · 国赛代码

本仓库是 **2026 年 CIMC（西门子杯）工业嵌入式系统开发赛项国赛**（全国总决赛）的参赛代码。

## 硬件平台

- 主控：**GD32F4xx**（兆易创新，ARM Cortex-M4）
- 平台：2025 CIMC IHD V04
- 主题：**PT100 温度采集与控制**

## 工程组成

工程分为两个独立的 Keil 项目：

- `APP/` — 应用程序（用户业务功能）
- `BootLoder/` — 引导程序（支持 IAP 在线升级）

## APP 功能模块（`APP/Function/`）

| 模块 | 功能 |
| --- | --- |
| `sample` | PT100 温度采样 |
| `alarm` | 报警处理 |
| `param` | 参数配置与存储 |
| `report` | 数据上报 |
| `sleep` | 低功耗休眠 |

## 目录结构

`APP/` 与 `BootLoder/` 各自独立，均包含：

- `CMSIS/`、`Library/` — GD32 库与 CMSIS 核心
- `Driver/` — 板级驱动
- `Protocol/` — 通信协议
- `Startup/`、`User/` — 启动文件与主程序
- `project/` — Keil 工程（`CIMC_GD32_Template.uvprojx`）
- `system/` — 系统配置

## 开发环境

- **Keil MDK 5.36.0.0** 编译
- PACK：CMSIS 5.8.0、GigaDevice `GD32F4xx_DFP`、`GorgonMeducer.perf_counter 2.3.3`
- 队伍编号：**2026812995**

## 说明

仓库仅包含源码。`Objects/`、`Listings/` 等编译产物已通过 `.gitignore` 排除，编译时自动生成。
