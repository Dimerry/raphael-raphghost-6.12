# 2026-12-17 Raphael 6.12 port 调试进度

本目录记录 2026-12-17 夜间对 `Dimerry/raphael-raphghost-6.12` `port-6.12` 分支启动失败的排查结果。

## 内容

- [`PROGRESS-2026-12-17.md`](PROGRESS-2026-12-17.md)：完整排查报告、当前结论和下一步计划
- [`port-6.12-debug.patch`](port-6.12-debug.patch)：相对原始 `port-6.12` 的调试改动汇总（含 bootcrumb、`bc_stage`、qcom_scm checkpoint、临时禁用部分驱动等）
- [`fastcharge-diagnosis-zh.md`](fastcharge-diagnosis-zh.md)：原有的快充故障诊断与修复建议
- [`evidence/stage-pages.txt`](evidence/stage-pages.txt)：`dfps_data_mem` 8 页 stage 原始读回数据
- [`tools/`](tools/)：本次使用的辅助工具
  - `bpfr.c`：eBPF 任意内核内存读取工具
  - `init_wrap5.c`：恢复镜像 PID1 wrapper，读取 8 页 dfps 数据到 cache
  - `mkboot.py` / `lz4legacy.c`：本地快速重打包 boot.img 工具

## 关键结论

- 手机已恢复原始 **Zundamon 6.12.96** 备份并正常开机，ADB 正常。
- port 内核可以走完通用 arm64 启动链路和多轮 initcall，最终停在 `really_probe()` 对 `regulator-wide-actuator-regulator`（驱动 `reg-fixed-voltage`）的 deferred probe 流程中。
- 该节点定义在 `stock.dts`：

```dts
wide_actuator_regulator: regulator-wide-actuator-regulator {
    compatible = "regulator-fixed";
    regulator-name = "wide_actuator_regulator";
    regulator-min-microvolt = <0x2ab980>;
    regulator-max-microvolt = <0x2ab980>;
    regulator-enable-ramp-delay = <0x64>;
    enable-active-high;
    gpio = <0x39 0x53 0x00>;
    pinctrl-names = "default";
    pinctrl-0 = <0x202>;
    vin-supply = <0x140>;
    phandle = <0x12e>;
};
```

下一步应从 `pinctrl_bind_pins()`、GPIO、上游 `vin-supply` 和 `reg_fixed_voltage_probe()` 内部继续细分定位。
