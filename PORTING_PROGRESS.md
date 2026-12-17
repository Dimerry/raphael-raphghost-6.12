# Redmi K20 Pro (raphael / SM8150) Linux 6.12 port progress

Updated: 2026-12-17 (WIP, continuing on another machine)

## Where to continue

- GitHub fork: https://github.com/Dimerry/raphael-raphghost-6.12
- Branch: `port-6.12` (base `e300d8ece` + WIP port commits)
- WIP release: https://github.com/Dimerry/raphael-raphghost-6.12/releases/tag/wip-2026-12-17
  (assets: `raphael-6.12-port.zip`, `Image.gz-dtb`,
  `boot-zundamon-6.12.96.img` recovery backup, plus latest screen-debug kernel
  `Image-screen-debug`, `Image-screen-debug.gz`, `raphael-screen.dtb`)

This branch (`port-6.12`) contains the work-in-progress port of the Zundamon 5.4
vendor drivers into the public 6.12 RaphGhost tree, targeting Redmi K20 Pro
(`raphael`, SM8150), HyperOS 4 (`OS4.0.0.16.XPCCNXM`), A-only boot, KernelSU.

## Current status (short)

- Source compiles successfully (`out/arch/arm64/boot/Image` + `Image.gz`,
  `UTS_RELEASE=6.12.96-RaphGhost-KSUN-ge300d8eced4e-dirty`).
- AnyKernel3 package (with patched mainline DTB, dtbo flash removed) builds:
  `raphael-6.12-port.zip`, `Image.gz-dtb`.
- **Not yet booting successfully on device.** Three test kernels with the
  patched mainline/dsi DT and PHY fixes did not bring up ADB/USB; pstore produced
  no panic record. It is still unknown whether the failure is early boot
  (config/ARM64 errata/KGSL/base tree), display mainline DRM, or boot image
  repack. Device was recovered to the working Zundamon 6.12.96 boot image after
  each test.
- Latest debug experiment: **build completed 2026-12-17 17:17 (`MAKE_EXIT=0`)**.
  Disabled `CONFIG_DRM_MSM`, enabled `VT`/`VT_CONSOLE`/`FRAMEBUFFER_CONSOLE`/`FONT_8x16`
  and `DRM_SIMPLEDRM`, enabled `ARM64_ERRATUM_1286807` + `ARM64_ERRATUM_2441007`,
  built a simple-framebuffer console kernel (DTB `raphael-screen.dtb`, only
  `framebuffer@9c000000` enabled) to boot with boot-image cmdline
  `console=tty0 initcall_debug` and see panic/hang output on the physical screen.
  Build artifacts (also uploaded to the WIP release as `Image-screen-debug`,
  `Image-screen-debug.gz`, `raphael-screen.dtb`):
  - `out/arch/arm64/boot/Image` — 33859592 B,
    SHA256 `91dba055d977497c4eb56dee2c255d55151dcd88e72ccfb96b23dbcb0eb28979`
  - `out/arch/arm64/boot/Image.gz` — 13341469 B,
    SHA256 `cd3865c5c9b8e4266c538c7365b0f78cfd971cc62b3ce3d7f43c5cf925779c17`
  - `raphael-screen.dtb` — 348598 B,
    SHA256 `923d2d3860efc06fbb2889236f5f800ba67dfdfe5adad5b191a15e3d27de7b23`
  Note: `olddefconfig` still selected `CONFIG_CMDLINE_FROM_BOOTLOADER=y`, so the
  built-in `CONFIG_CMDLINE` was not applied; the console args must be added by
  editing the boot image header (`magiskboot unpack -h`, edit `cmdline=`, repack),
  e.g. `hdrtest.img`. This screen-debug kernel has NOT been flashed/tested yet.

## What was ported / changed

1. **Charger + USB PD stack** (from Zundamon 5.4 reference):
   - `drivers/power/supply/qcom/*` (65 files), `drivers/usb/pd/*` (5 files),
     headers (`include/linux/power_supply.h`, `include/linux/qti_power_supply.h`,
     `include/dt-bindings/iio/qti_power_supply_iio.h`, `include/linux/pmic-voter.h`,
     `include/linux/qpnp/*`, `include/linux/usb/usbpd.h`, etc.).
   - 6.12 API fixes: const class/class_attr callbacks, `class_create(name)`,
     void platform remove, fwnode_xlate IIO, void debugfs, thermal API,
     qcom-pbs APIs, revid subtypes, extra `POWER_SUPPLY_PROP_*` fields,
     fg_gen4 IIO/fastcharge props.
   - Fast-charge HAL nodes per `docs/fastcharge-diagnosis.md`:
     - `bms/fastcharge_mode` (qpnp-fg-gen4, writable)
     - `battery/night_charging` (qpnp-smb5)
     - `wireless/reverse_chg_mode` (qpnp-smb5; wireless psy now always registered)
     - `qcom-battery/wls_power_max` (battery.c)
     - `usb/pd_active`, `usb/pd_authentication`, `usb/apdo_max`,
       `usb/fastcharge_mode` (qpnp-smb5); writing `pd_authentication` also calls
       `smblib_set_fastcharge_mode`; SOC>=95% or temp out of range blocks enable,
       PD detach clears. `policy_engine.c` fixed `USBPD_IIO_PD_ACTIVE` name clash
       and `ret = 0` in `usbpd_select_pdo`.

2. **Touch**:
   - Goodix GT9886 driver copied to `drivers/input/touchscreen/goodix_driver_gt9886/`
     and fixed for 6.12 (`linux/unaligned.h`, `linux/atomic.h`, `linux/uaccess.h`,
     `strscpy`, single-arg i2c probe, void remove, `class_create`,
     `proc_ops`, pinctrl include, cpu_latency_qos, backlight notifier stub,
     `msm_drm_notify`).
   - Xiaomi touch driver in `drivers/input/touchscreen/xiaomi/` (fixed
     `noop_llseek`, `class_create`, void remove).
   - `drivers/soc/qcom/msm_drm_notify.c` + `include/linux/msm_drm_notify.h`
     (`CONFIG_MSM_DRM_NOTIFY=y`).
   - Firmware extracted from ihex and enabled via `EXTRA_FIRMWARE`:
     `firmware/raphael/goodix_gt9886_cfg_f11.bin` (1730 B),
     `goodix_gt9886_fw_f11.bin` (88320 B),
     `CONFIG_EXTRA_FIRMWARE_DIR="firmware/raphael"`.

3. **Display**:
   - Mainline DRM MSM display stack enabled: `DRM_MSM`, `DRM_MSM_DPU`,
     `DRM_MSM_DSI`, `DRM_MSM_DSI_7NM_PHY`, `DRM_MSM_DP`.
   - Added `drivers/gpu/drm/panel/panel-samsung-ea8076.c` (EA8076 1080x2340
     cmd mode, init/off DCS sequences, backlight max 2047, reset GPIO, 4 lanes,
     60 Hz; `DRM_PANEL_SAMSUNG_EA8076`).
   - Excluded mainline adreno GPU objects from `drivers/gpu/drm/msm/Makefile`,
     stubbed `adreno_load_gpu`/`adreno_register`/`adreno_unregister` in `msm_drv.c`,
     removed `qcom,kgsl-3d0` match from mainline `msm_drv.c`/`adreno_device.c`.
     GPU stays on KGSL (`CONFIG_QCOM_KGSL=y`).
   - Patched DTB derived from device `template/dtb` (decompiled to
     `template_raw.dts`): enabled `display-subsystem@ae00000`,
     `display-controller@ae01000`, `dsi@ae94000`, `phy@ae94400`; output
     `raphael-mainline.dtb` (348586 B) / `raphael-mainline.dts`, keeping
     existing overlay nodes (`xiaomi-touch`, panel supplies, etc.).
   - `raphael-screen.dtb` (348598 B) is the screen-console debug DTB from
     `template_raw.dts` with only `framebuffer@9c000000` set `okay`.
   - `raphael-stock.dtb` (348602 B) is the unmodified template DTB.

4. **Build fixes** (from Renz's `e47271d` "RaphGhost: fix pre-existing 6.12
   build failures", applied to this tree):
   - KGSL 6.12 fixes, SCM GPU aperture APIs
     (`qcom_scm_set_gpu_smmu_aperture`, `qcom_scm_kgsl_set_smmu_lpac_aperture`),
     `drivers/uapi/*.h` headers for KernelSU, disabled TFA98xx stub /
     `RAPHAEL_AUDIO_TECHPACK`, removed in-tree `fs/susfs.o` from `fs/Makefile`,
     kept `include/linux/susfs.h` declarations.
   - ARMv8.3+ features disabled per Renz safe config: `ARM64_CNP`, `PTR_AUTH`,
     `PTR_AUTH_KERNEL`, `AMU_EXTN`, `TLB_RANGE`, `BTI`, `BTI_KERNEL`, `MTE`,
     `EPAN`, `POE`, `SVE`, `SME`; LSE atomics/PAN kept. (Re-enable
     `ARM64_ERRATUM_1286807` and `ARM64_ERRATUM_2441007` as Zundamon had them y.)
   - `CONFIG_PHY_QCOM_QMP_COMBO`, `PHY_QCOM_QMP_USB`, `PHY_QCOM_QMP_PCIE`,
     `PHY_QCOM_QMP_PCIE_8996` enabled (they were missing vs Zundamon live config).
   - Debug config also enabled panic-on-oops, hung-task/lockup panics,
     `DETECT_HUNG_TASK`, `DEFAULT_HUNG_TASK_TIMEOUT=10`, soft/hard lockup
     detectors, pstore ramoops/pstore console/pmsg, `DEBUG_FS`, `SLUB_DEBUG`.
     pstore was empty after failed test boots (ramoops exists at
     `0xa1600000`, size 8 MB, ECC 16; Zundamon sees "uncorrectable error in
     header" on boot).

## Important current state / known discrepancies

- Source tree: `/root/raphael-6.12/source` (WSL Ubuntu 24.04), branch `port-6.12`,
  base commit `e300d8ece` ("gpu: msm-kgsl: Add Qualcomm KGSL GPU driver for SM8150").
- Out-of-tree build dir: `/root/raphael-6.12/out` (`O=...`).
- Build command: `make -C /root/raphael-6.12/source O=/root/raphael-6.12/out ARCH=arm64 LLVM=1 -j2`
  (WSL clang 18.1.3, `/root/bin/clang` symlink used in scripts).
- Active out `.config` was copied to `debug/config-debug-current` (may lag
  current build by minutes; regenerate/copy after build completes).
  `debug/config-current` is the earlier config snapshot.
- Zundamon 6.12.96 live `/proc/config.gz` reference saved as
  `debug/zundamon-6.12.96.config`.
- Device: USB ADB serial `73b3a77c`; use `adb -s 73b3a77c`. Fastboot uses
  `fastboot -s 73b3a77c` with Google USB driver installed on host. Never accept
  KernelSU's fake "发现新版本：32767" banner.
- To recover device after a non-booting test kernel:
  1. On phone hold Power ~15 s to power off, then Vol Down + Power to enter
     fastboot (no ADB when kernel hangs).
  2. On host: `fastboot -s 73b3a77c flash boot <backup>\boot-zundamon-6.12.96.img`,
     then `fastboot -s 73b3a77c reboot`.
  3. ADB returns in ~20 s; Zundamon 6.12.96 is restored.
- Backups (Windows host, NOT in git; SHA256 recorded so they can be verified):
  - `backup/boot-zundamon-6.12.96.img` — 134217728 B,
    SHA256 `07adccef83ed58f6afe9d54868fc8826f71413d58a07b3ac46e1a29cfef02e7c`
  - `backup/dtbo-zundamon-6.12.96.img` — 33554432 B,
    SHA256 `35d43748715a8e899f1b4d62825b66333694f0eda29bdd6b804b1828d67dd6fa`
  - `backup/recovery-zundamon-6.12.96.img` — 67108864 B,
    SHA256 `4161f9f59b510d5dac34d1e21138e9f904aab0f9ad4b86664ff908ec8e84b8bf`
    (stock-style recovery, not TWRP/OrangeFox)
  - `raphael-6.12-port.zip` — 14918992 B,
    SHA256 `705cdb3ee1311689a278cde2fce13cf0fe2a38d5f9f475d45ca4aecf9a51dbf2`
  - `Image.gz-dtb` — 13953355 B,
    SHA256 `2e4144affa3c45ff6f893eb93287c6b8e9d6822c745d34e8ec9bc8a24422ae4b`
    (these package hashes are from the 14:54 build, before the latest debug
    config/kernel changes)
- AnyKernel3 package: template copy with `dtbo.img` and `flash_generic dtbo`
  removed, `kernel.string` changed to `Raphael 6.12 charge/touch/display port`,
  DTB = `raphael-mainline.dtb`. `debug/scripts/wsl-package.sh` rebuilds
  `raphael-6.12-port.zip` and `Image.gz-dtb` from current `out/Image.gz`.
- Device test image pipeline (used previously):
  - Push `out/arch/arm64/boot/Image` to `/data/local/tmp/ak/Image*` and DTB to
    `/data/local/tmp/ak/raphael-mainline.dtb`; on device use 32-bit ARM
    `/data/local/tmp/ak/magiskboot` and `boot-orig.img` (dd of `/dev/block/by-name/boot`,
    128 MB) to repack: unpack header, replace `kernel` and `kernel_dtb`,
    optionally edit `header` cmdline, `../magiskboot repack boot-orig.img testN.img`,
    pull image, then `fastboot -s 73b3a77c flash boot ...` and reboot.
  - `fastboot boot <image>` prints OKAY but did not reliably boot the downloaded
    image (appears to boot from boot partition); must flash `boot`.
  - Bootloader cmdline already includes serial console
    `console=ttyMSM0,115200n8 earlycon=msm_geni_serial,0xa90000 ... kpti=off`.
  - Earlier test image `test3.img` header verified to contain raw `Image` +
    `raphael-mainline.dtb`, `KERNEL_FMT=gzip`, VBMETA preserved; repack pipeline
    was validated by hash/unpack, BUT repacked original Zundamon image
    (`rt/out-orig.img` on device) has not yet been flashed to isolate
    bootloader/repack vs kernel.
- `fastboot flash` output includes harmless `Failed to fetch first 1048576 bytes
  of super partition` / PowerShell NativeCommandError noise; flash still OKAY.

## Next steps

1. Check the screen-console debug build (`debug/scripts/screen-debug-build.sh`);
   when `out/arch/arm64/boot/Image` updates, push it with `raphael-screen.dtb`
   and edit boot header cmdline to add `console=tty0 initcall_debug`, repack,
   flash, and watch the phone screen for the last initcall/panic.
   - If console shows nothing at all: suspect boot image/kernel load/very early
     boot; flash a repack of the unchanged Zundamon boot image to verify
     bootloader accepts magiskboot-repacked images, then bisect config/binary.
   - If console shows panic: fix the reported driver/initcall.
2. If screen console works and reaches userspace: restore `DRM_MSM=y` and switch
   back to `raphael-mainline.dtb`, verify display/touch, then package.
3. Once kernel boots to ADB, verify:
   - `/proc/version` is `6.12.96-RaphGhost-KSUN...`
   - dmesg shows SMB5, FG gen4, PD policy engine, Goodix GT9886, xiaomi-touch,
     panel-samsung-ea8076, DRM MSM, DWC3/QMP USB, UFS probes.
   - sysfs nodes exist: `/sys/class/power_supply/bms/fastcharge_mode`,
     `battery/night_charging`, `wireless/reverse_chg_mode`,
     `/sys/class/qcom-battery/wls_power_max`, and
     `usb/{real_type,type,quick_charge_type,pd_active,pd_authentication,apdo_max}`.
   - test touch (screenshot/input events), display brightness, suspend/resume,
     and fast charging with Cuktech 120 W charger (manual `select_pdo` test
     to confirm Max charging voltage -> 9 V/PPS; policy engine currently
     mainline/unmodified beyond compile fixes).
4. Rebuild final `Image.gz` + `raphael-mainline.dtb` + AnyKernel3 zip and update
   local Windows project folder + backups. Do not flash dtbo.
