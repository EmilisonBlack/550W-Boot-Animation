# 550W 原生开机动画 · x64 UEFI

开机后先读 CPU 特性、枚举 PCI 设备、抽样读写 1 MiB 自己申请的内存，然后用 UEFI 图形输出协议（GOP）播放动画。硬件信息只显示在屏幕上。程序没有网络功能，不保存设备信息，不写磁盘、BCD 或固件变量。这段短自检无法代替完整的硬件诊断。

| 自检阶段 | 动画最后一帧 |
| --- | --- |
| ![QEMU 中枚举的 CPU、PCI 和内存抽样结果](../assets/uefi-inventory.png) | ![在 1280 × 800 的虚拟屏幕上画出的 550W](../assets/uefi-title.png) |

这两幅截图来自本版 QEMU 测试。浏览器预览仍保留最早的笔记本角标，原生版省去了那两处机型和内存文字。

## 先选一条路

| 本地构建产物 | 用途 | 按 Esc |
| --- | --- | --- |
| `build/usb/EFI/BOOT/BOOTX64.EFI` | 在虚拟机或独立 U 盘试播，停留约两秒后返回固件 | 提前返回固件 |
| `build/windows/EFI/550W/550W.efi` | 在已有 Windows 的同一 EFI 系统分区内独立运行，播放后启动 Windows | 跳过动画，继续进入 Windows |

**支持范围**为 x86-64 UEFI、可用的 GOP 图形输出和至少 640 × 400 的当前显示模式。按 16:10 等比居中，最高画布为 2560 × 1600。没有 ARM64、32 位 EFI 或传统 BIOS 版本。Windows 版要求原版启动器位于标准位置，且固件能单独选择一个 EFI 文件。第一次建议走虚拟机路线。

**真机风险**　源码构建的是未签名程序。开启 [Secure Boot](https://learn.microsoft.com/en-us/windows-hardware/design/device-experiences/oem-secure-boot) 的机器可能拒绝运行。遇到拒绝请使用虚拟机，或交由设备管理员按设备的签名策略处理。不要删除固件密钥、替换原版引导文件或照搬开发纪实中的旧方案。启动环境变化可能触发 [BitLocker 恢复](https://learn.microsoft.com/en-us/windows/security/operating-system-security/data-protection/bitlocker/recovery-overview)。真机测试前备份重要文件，确认可在另一台设备上[找回自己的恢复密钥](https://support.microsoft.com/en-us/windows/find-your-bitlocker-recovery-key-6b71ad27-0b89-ea08-f143-056f5ab347d6)。不要把密钥发到 GitHub。

<a id="build"></a>
## 1 · 编译

下载并解压**整个项目**。编译器需要 [MinGW-w64](https://www.mingw-w64.org/downloads/) 的 x64 GCC，另需 Python 3.10 或更新版本和 Pillow。第一次运行会下载固定版本的 GNU-EFI 头文件压缩包，核对 SHA-256 后存在本机 `native/build/`，以后可离线使用。程序本身不需要 Python。

在仓库根目录打开普通 PowerShell，先检查工具链。以下命令在 Windows 上执行。

```powershell
gcc -dumpmachine
python --version
```

第一行应输出 `x86_64-w64-mingw32`。若找不到 GCC，请先把 MinGW-w64 的 `bin` 目录加入 PATH。然后运行以下命令。

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install Pillow
.\.venv\Scripts\python.exe native\build.py --test
```

看到七种尺寸的 `PASS` 和两个 EFI 的 SHA-256 后，再从 `native/build/` 取文件。构建只生成本地文件，没有安装步骤，也不需要管理员权限。可用 `--cc` 指定编译器路径。Linux 可尝试使用 `x86_64-w64-mingw32-gcc` 交叉编译并运行 `python3 native/build.py`，省去只在 Windows 上执行的 `--test`。本次实测环境是 Windows、Python 3.14 和 MinGW-w64 GCC 14.2。

<details>
<summary>离线准备和依赖来源</summary>

如果构建机器无法连接 GitHub，可以在别处下载 [GNU-EFI 源码归档](https://codeload.github.com/ncroxon/gnu-efi/zip/fb85278e13f06580885e6509937ef38079ca086e)，保持 ZIP 原样放到 `native/build/gnu-efi.zip`，并预先安装 Pillow。脚本只取头文件与授权说明。若散列不匹配，先确认文件来源和内容，不要关掉验证。

使用的是 [GNU-EFI 头文件](https://github.com/ncroxon/gnu-efi/tree/fb85278e13f06580885e6509937ef38079ca086e/inc)。自行分发构建产物时，请查阅归档中的 [LICENSE](https://github.com/ncroxon/gnu-efi/blob/fb85278e13f06580885e6509937ef38079ca086e/LICENSE) 与 `licenses/` 下对应的声明。仓库不分发 Windows、固件镜像或预编译启动文件。

</details>

## 2 · 在虚拟机里先看一次

安装 QEMU，准备供虚拟机使用的**合并型 x64 OVMF 镜像**。把下面示例中的路径换成实际文件。只有分离的 CODE 和 VARS 时，可以在自己的 UEFI 虚拟机中把 `build/usb` 里的目录树放到空白虚拟 FAT32 盘上启动。不要把机器主板的 BIOS 备份拿来用。

```powershell
.\.venv\Scripts\python.exe native\preview.py --firmware "C:\OVMF\OVMF.fd"
```

可加 `--qemu` 指向 `qemu-system-x86_64.exe`，用 `--share` 指定 QEMU 的 ROM 目录。预览工具只挂载临时目录中的只读虚拟 U 盘，关闭虚拟网卡，不接入主机硬盘。结束时可能出现固件菜单或 Shell，关闭虚拟机窗口即可。这个测试只验证试播版。

## 3 · 在 U 盘上试播

1. 选一个已备份、空白、已有 FAT32 分区的 U 盘。用文件管理器确认盘符与容量。如果盘上已有 `EFI` 文件夹，换一只空盘。
2. 将 `native/build/usb/` 里面的 **EFI 文件夹**复制到 U 盘根目录。最终相对路径应为 `\EFI\BOOT\BOOTX64.EFI`，符合 [UEFI x64 可移动介质文件名约定](https://uefi.org/specs/UEFI/2.11/03_Boot_Manager.html)。
3. 从电脑的一次性启动菜单选择该 U 盘的 UEFI 项。正常情况下会看到绿色自检、红白字标、地球网格，然后返回固件。固件接下来可能显示菜单或继续尝试其他启动项。
4. 拔下 U 盘后按原方式启动。看不到 U 盘入口、固件拒绝加载、花屏或卡住时，先停止真机测试，保留原有启动路径。

<a id="windows"></a>
## 4 · 让动画后面接上 Windows

仅适合熟悉 EFI 系统分区（ESP）并能从固件菜单直接选回 Windows Boot Manager 的用户。先试过上面的 U 盘版，再确认电脑的固件支持 **Boot from EFI File** 或单独添加文件启动项。若电脑受组织管理、系统分区不明、已有第三方引导替换或没有独立选择入口的能力，请停在试播版。

Windows 版只接受自身位于下面第一条路径的启动方式。它用固件提供的当前设备句柄，在**同一分区**加载第二条路径。找不到原版就报错并返回，不会遍历其他盘猜哪个是 Windows。

```text
EFI/
├── 550W/550W.efi                 新增的独立应用
└── Microsoft/Boot/bootmgfw.efi   已有的微软启动器，保持原样
```

### 放置和核对文件

在项目根目录打开管理员 PowerShell。以下示例使用空闲的 `S:`。先确认盘符没有被占用。仅当 [mountvol](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/mountvol) 挂载的是你打算启动的 Windows 所在 ESP 时再继续。如果有多套 Windows，请先自行确认对应分区。

```powershell
mountvol.exe S: /S
Get-AuthenticodeSignature -LiteralPath 'S:\EFI\Microsoft\Boot\bootmgfw.efi' |
    Format-List Status,SignerCertificate
Test-Path -LiteralPath 'S:\EFI\550W'
```

**只有**挂载成功、原版签名状态为 `Valid`、签名者为 Microsoft Windows，且最后一行是 `False`，才继续。否则停止并卸载刚才创建的挂载点。下面用不覆盖已有文件的方式复制，源文件来自自己的构建结果。

```powershell
$source = (Resolve-Path -LiteralPath '.\native\build\windows\EFI\550W\550W.efi' -ErrorAction Stop).Path
$target = 'S:\EFI\550W\550W.efi'
New-Item -ItemType Directory -Path 'S:\EFI\550W' -ErrorAction Stop
[System.IO.File]::Copy($source, $target, $false)
(Get-FileHash -LiteralPath $source).Hash -eq (Get-FileHash -LiteralPath $target).Hash
```

应输出 `True`。如有任何报错或不一致，停止测试。只对自己这次成功挂载的空闲盘符执行下面一行，解除挂载。

```powershell
mountvol.exe S: /D
```

### 先单次试启动，再决定是否常用

- 从固件文件选择器运行 `\EFI\550W\550W.efi`。如果固件只支持添加独立入口，命名为 **550W**，先从一次性菜单选它，不修改原有 Windows Boot Manager。不要把试播版放到内置盘的默认路径。
- 预期顺序为自检、动画、原版 Windows 启动器、登录界面。先检查正常播放，再测试 Esc 跳过，并单独确认原 Windows 入口仍能使用。需要每次自动播放时，才在固件界面把已验证的独立入口排在前面。部分电脑会重置排序，此时仍可从一次性菜单选择。
- **恢复**时先选原来的 Windows Boot Manager 并将其恢复到首位。确认系统能正常进入后，从固件菜单移除自己新增的 550W 条目。独立文件留在原处也不会覆盖 Windows。需要清理时只移除本次复制且哈希一致的 `\EFI\550W\550W.efi`，保留其他文件。

### 为什么还有品牌图或转圈？

厂商画面可能在 550W 被调用前出现。播放器会尝试通过 Boot Logo 协议提交最后一帧，随后由 Windows 决定是否重新绘屏。原机曾针对单个 Windows 10 启动项设置过 `nobootuxprogress`，这属于额外的系统配置。通用版不修改 BCD，也不能保证其他版本的 Windows 隐藏加载指示器。不要导入别人的 BCD。关于修改启动参数的风险可参考 [Microsoft BCDEdit 说明](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/bcdedit--set)。

## 排查问题

| 现象 | 检查方向 |
| --- | --- |
| 直接进入 Windows，没有自检 | 确认实际选择了 550W 入口。先用独立 U 盘验证显示。 |
| `Check 550W location`，状态低位为 3 | 启动来源不是预期的独立文件路径，或固件提供了不支持的设备路径格式。 |
| 同一提示，状态低位为 14 | 本次测试中为同分区缺少目标文件。不要从别人的电脑复制启动器。 |
| 固件提示安全策略拒绝 | 保持原策略，改用虚拟机。 |
| 有自检，动画跳过 | 检查 Esc、GOP、内存申请、时钟校准和数据校验。Windows 版会尽量继续启动已加载的原版。 |
| 拍照或提 issue | 写明机型、固件模式、分辨率和错误码即可。请遮住序列号、账号、磁盘标识和密钥。 |

## 源码和实测边界

- [pack.py](pack.py) 读取公开 PNG 和 [animation.js](../animation.js) 中的笔画数据，给每个非黑像素编码位置、颜色与出现时间。只解析坐标数组，不执行 JavaScript。这个版本不用原机的 LZ4 动画包。
- [render.h](render.h) 校验长度、CRC32 和像素边界，按时间生成 150 个播放时间点。掉帧时直接算出当前应呈现的像素值。[main.c](main.c) 负责自检、局部刷新和全帧回退。[inventory.h](inventory.h) 只在当前机器上读取硬件信息。
- [handoff.h](handoff.h) 只编入 Windows 版。通过 [UEFI LoadImage 和 StartImage](https://uefi.org/specs/UEFI/2.11/07_Services_Boot_Services.html) 请求固件加载原版启动器，尊重加载失败和安全策略拒绝。
- [test.c](test.c) 在宿主机内存中模拟路径和策略错误，检查损坏数据、跳帧，以及 640×400、800×600、1024×768、1366×768、1920×1080、2560×1600、3840×2160 下的缩放和最终像素。这里没有七台显示器的真机测试。
- 实测使用 QEMU、x64 UEFI 和 1280×800 虚拟显示。试播版能返回菜单。Windows 版在隔离的虚拟 FAT 卷上由测试入口调用，动画结束后通过微软签名的启动器进入 Windows PE 命令行。移走目标文件、放错自身目录时均返回固件。尚未在其他品牌的物理电脑或完整 Windows 桌面环境验证通用版。
