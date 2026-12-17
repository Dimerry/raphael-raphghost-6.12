# Redmi K20 Pro 超级快充故障：实测记录与修复建议

- 日期：2026-12-16 / 17
- 设备：Redmi K20 Pro（raphael），HyperOS 4（OS4.0.0.16.XPCCNXM）
- 内核：`6.12.96-Zundamon-Extreme-v1.0-beta1-fix`（#1 SMP PREEMPT）
- 测试充电器：酷态科 10 号 Ultra（120W，USB-C PD）
- 对照充电器：旧小米快充头（显示“快速充电”）
- 状态：已诊断并准备好可回滚的补丁内核包，**尚未刷入**

---

## 1. 现象

- 插上酷态科 PD 充电器后，系统只显示普通“快充中”，**“超级快充”不激活**。
- 实际充电功率约 **13W**，远低于充电器能力。

## 2. 实测数据

### 2.1 电池状态（`dumpsys battery`，PD 充电中）

| 项目 | 值 |
|---|---|
| AC powered | true |
| Max charging current | 2550000 ~ 2800000 µA |
| Max charging voltage | **5000000 µV（5V）** |

即约 **5V × 2.6A ≈ 13W**，属于普通 5V 快充。

### 2.2 内核 power_supply 上报

| 节点 | 值 | 说明 |
|---|---|---|
| `usb/real_type` | `USB_PD` | 已识别为 PD |
| `usb/quick_charge_type` | `2` | **假阳性**（见下） |
| `usb/pd_authentication` | 非零（已验证） | PD 认证通过 |

`quick_charge_type=2` 并不代表真的在闪充。4.14 源码 `smblib_get_quick_charge_type()` 的逻辑是：只要 `real_charger_type == USB_PD && pd_verifed` 就返回 `QUICK_CHARGE_FLASH`（枚举：NORMAL=0、FAST=1、FLASH=2、TURBO=3）。它只看“PD 已认证”，不看实际电压/功率。

### 2.3 SystemUI / 框架侧

日志中 `MiuiChargeController` 打印：

```
chargeSpeed=1  isRapidCharge=false  isSuperCharge=false
isStrongSuperCharge=false  maxChargingWattage=-1  miuiChargerVerified=-1
```

- `chargeSpeed=1`：普通快充
- `maxChargingWattage=-1`、`miuiChargerVerified=-1`：**没有拿到**充电器功率和 PD 验证信息

### 2.4 MiCharge HAL 报错（日志 `wifi_charge2.log`）

```
E/IMiCharge: MiCharge transact failed. android.os.RemoteException: HwBinder Error: (-74)
E/IMiCharge: only support aidl interface
E/vendor.xiaomi.hardware.micharge@1.0-service: Failed to open node /sys/class/power_supply/bms/fastcharge_mode
E/vendor.xiaomi.hardware.micharge@1.0-service: Failed to open node /sys/class/power_supply/battery/night_charging
E/vendor.xiaomi.hardware.micharge@1.0-service: Failed to open node /sys/class/power_supply/wireless/reverse_chg_mode
E/vendor.xiaomi.hardware.micharge@1.0-service: Failed to open node /sys/class/qcom-battery/wls_power_max
```

HAL 读取这 4 个节点失败，随后 Java 侧 `IMiCharge` 事务以 `HwBinder Error: (-74)` 失败，`MiuiBatteryServiceImpl` 拿到 `argument = null`。

## 3. 根因分析

故障实际包含**两个相互独立的问题**：

### 3.1 问题 A：快充识别链路（UI 显示）

内核里根本没有 HAL 需要的节点：

- `power_supply_sysfs.c` 有 `fastcharge_mode` 属性定义，但没有任何驱动实现 `POWER_SUPPLY_PROP_FASTCHARGE_MODE`。
- `bms` 电源类由 `qpnp-fg-gen4.c` 注册，属性表中没有该属性，因此 `/sys/class/power_supply/bms/fastcharge_mode` 不存在。
- `smb5-lib.h` 声明了 `smblib_get_fastcharge_mode()` / `smblib_set_fastcharge_mode()`，但 `smb5-lib.c` 没有实现。
- `night_charging`、`reverse_chg_mode`、`wls_power_max` 同样缺失。

链路：HAL 读节点失败 → MiCharge 事务失败（-74）→ 框架拿不到 `PD_VERIFIED` / `POWER_MAX` → `miuiChargerVerified=-1`、`maxChargingWattage=-1` → SystemUI `isSuperCharge=false`。

### 3.2 问题 B：PD 没有升压（实际功率）

- `policy_engine.c` 的设计：固定 PDO 最高 **9V**，且 9V 时电流限到 **2A**（固定 PDO 最多 18W）；更大功率必须走 **PPS/APDO**（可指定 µV/µA）。
- 酷态科 120W 充电器的高功率通常需要 PPS 协商。
- `hvdcp_opti` 进程在运行，但实测中没有看到电压被提升，始终 5V。
- 无 root 时无法读取 `/sys/class/usbpd/usbpd0/*`，无法确认是否协商出了 9V/PPS 合同。
- `quick_charge_type=2` 是假阳性，**不能**作为“已升压”的证据。
- 旧小米头能正常“快速充电”，说明 5V/HVDCP 路径正常，问题集中在 **PD 高压/PPS 路径**。

> 注：问题 A 修好后 UI 可能显示“超级快充”，但如果 PD 仍停在 5V，实际功率不会变。两者必须分别验证。

### 3.3 与官方源码对比结果

| 对比对象 | 结论 |
|---|---|
| `MiCode/Xiaomi_Kernel_OpenSource` `raphael-p-oss`（K20 Pro 官方 4.14） | 同样缺这 4 个节点；PD 限压限流逻辑与 Zundamon 一致 |
| 同平台 `cepheus-q-oss`（4.14） | 同上；Zundamon 的充电驱动是官方代码的超集 |
| `alioth-r-oss`（4.19） | 小米官方**已有** `fastcharge_mode`、`night_charging`、`reverse_chg_mode` 的完整实现，可作移植参考 |
| `Dimerry/raphael-raphghost-6.12`、`portpulse-dev/...`、`RenzVillegas24/...` | 都是同一主线快照（6.12.96），不含 `drivers/power/supply/qcom` 与 `drivers/usb/pd`，无法编译 |
| `HeliumStudio-Dev/kernel_xiaomi_raphael` | 公开分支实际是 4.14.357 源码 |
| `raphael-6-12` 组织 | 全部仓库私有，6.12 源码不公开 |

## 4. 已准备的内核补丁（4.14，可回滚）

基于公开源码 `HeliumStudio-Dev/kernel_xiaomi_raphael`（`zundamon-evo-public`，4.14.357）修改：

| 文件 | 修改内容 |
|---|---|
| `drivers/power/supply/qcom/qpnp-fg-gen4.c` | 增加 `fastcharge_mode_enabled` 字段、get/set 处理、可写属性，并加入 `bms` 属性表 |
| `drivers/power/supply/qcom/smb5-lib.c` | 实现 `smblib_get_fastcharge_mode()` / `smblib_set_fastcharge_mode()`（SOC≥95% 不置位）；PD 拔出时联动清除 |
| `drivers/power/supply/qcom/qpnp-smb5.c` | `usb` 暴露 `fastcharge_mode`；写 `pd_authentication` 时联动设置快充标志；`wireless` 增加 `reverse_chg_mode`；`battery` 增加 `night_charging` |
| `include/linux/power_supply.h`、`drivers/power/supply/power_supply_sysfs.c` | 新增 `NIGHT_CHARGING` 枚举和属性，放在字符串属性（`MODEL_NAME`）之前，保证按整数打印 |
| `drivers/power/supply/qcom/battery.c` | `qcom-battery` 类增加 `wls_power_max` 节点 |

另外移除了依赖 Android clang 内置 MLGO 模型的 `-regalloc-enable-advisor=release` 编译选项。

### 构建产物

- 刷机包（AnyKernel3，沿用原发布包脚本）：
  `C:\Users\31490\Desktop\k20pro\Zundamon-Evo-4.14.357-fastcharge-fix-raphael.zip`
  17,832,326 字节，SHA256 `CD6BFF80EE627303129B60CFCC9A998F39B14C026398E56B9C2001717814A3EE`
- `Image.gz`：16,479,667 字节，SHA256 `8C491D49DC20DC70C23E02F062286565E364265C2802D7739C68EE7D0CEF9919`
- `dtb`：620,582 字节，SHA256 `340468A819B7F85B0CBA09CF96C171733A0A93523E1C22B9E687F933C1F4972B`
- 内核版本：`4.14.357-Zundamon-Evo`

> **重要**：这是 4.14 内核，不是 6.12。刷入后设备内核会从 6.12 退回 4.14。

## 5. 建议（按优先级）

1. **先取 root 做实测，再决定是否刷内核**（推荐）
   - `adb reboot bootloader` → `fastboot boot twrp-raphael.img`（临时启动，不刷 recovery）
   - 在 TWRP 中把 `boot`、`dtbo` 备份到电脑
   - 读取 `/sys/class/usbpd/usbpd0/*`（`src_cap_id`、`pdo_h`、`select_pdo`、`usbpd_verifed`、`contract`、`verify_process`）
   - 手动测试升压：
     `echo "<src_cap_id> <pdo> 9000000 2000000" > /sys/class/usbpd/usbpd0/select_pdo`
     或用 PPS PDO 指定 `9000000 3000000`
   - 观察 `Max charging voltage` 是否变为 9000000

2. **验证补丁内核**（可选）
   - 若愿意临时回到 4.14：刷入上面的 zip，重启后检查
     - `/sys/class/power_supply/bms/fastcharge_mode` 是否出现且可读写
     - HAL 的 `-74` 与 4 个 `Failed to open node` 是否消失
     - `chargeSpeed` / `isSuperCharge` / `miuiChargerVerified` 是否变化
   - 失败可回滚（见第 6 节）

3. **长期方案：修 6.12 源码**
   - 6.12 源码目前私有。内核是 GPL 代码，可向 Zundamon / RaphGhost 作者索取对应源码或更新的 beta。
   - 拿到 6.12.96（或更新）源码后，在同一位置打相同补丁，保留 6.12 内核。

4. **关于“更新的内核”**
   - RaphGhost 6.12.121（2026-12-13）只适用于 AOSP 6.12 ROM（DerpFest 17、Infinity X、RisingOS），发布说明明确不含 MIUI/HyperOS。
   - Zundamon 线最新公开版本仍是 6.12.96-beta1-fix。

5. **不要**
   - 不要在 HyperOS 4 上直接刷 RaphGhost 6.12.121。
   - 不要在没有 boot/dtbo 备份的情况下刷内核。
   - 不要把 `quick_charge_type=2` 当作快充正常的依据。

## 6. 风险与回滚

- bootloader 已解锁（`ro.boot.flash.locked=0`），fastboot 可用。
- 分区（非 A/B）：`boot → /dev/block/sdd49`，`dtbo → /dev/block/sdd45`。
- 备份：
  - TWRP：勾选 Boot、DTBO 备份到外置存储/电脑
  - 或 root 后 `dd if=/dev/block/bootdevice/by-name/boot of=/sdcard/boot-backup.img`
- 回滚：
  - `fastboot flash boot boot-backup.img` + `fastboot flash dtbo dtbo-backup.img`
  - 或 TWRP Restore

## 7. 尚未验证的假设

- 补上 `fastcharge_mode` 等节点后，HAL `-74` 是否**全部**消失（部分 -74 可能来自其他事务）。
- 补丁内核能否让 SystemUI 显示超级快充。
- PD 能否被手动/自动提升到 9V 或 PPS 高压。
- 酷态科充电器与线材在本机 PD PHY 上的实际 PDO 列表。

## 8. 证据文件

- `C:\Users\31490\Desktop\k20pro\wifi_charge2.log`：PD 充电时的完整 logcat
- `C:\Users\31490\Desktop\k20pro\wifi_battery2.txt`：`dumpsys battery` 输出
- `C:\Users\31490\Desktop\k20pro\ks.png` / `ks.jpg`：KernelSU 管理器状态截图
