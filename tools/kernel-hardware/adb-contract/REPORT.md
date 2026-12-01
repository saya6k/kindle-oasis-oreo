# Lab126 3.0.35 g_ffs and the AOSP 8.1 adbd interface contract

**This kernel's old FunctionFS and AOSP 8.1's V1 descriptor fallback are compatible in the source; exporting the modules and mounting ep0 alone still does not prove a USB ADB that authenticates and never uses TCP.** The joints confirmed are: the ARC platform driver must probe successfully first, the old composite driver limits retries after a failure, the framework wiring for the first-authorisation UI is missing, and libusb requires a non-empty serial. The USB-only adbd build switch is implemented separately; this report does not change it.

Scope: read-only Amazon 3.0.35, the configuration/patches owned at the time and the fixed AOSP `android-8.1.0_r81`. No module was loaded, no Kindle was touched, no key or private asset was read and no device ID was queried. The public sources are cached in `sources/`; `sourcehashes.json` and `aosp-sourcehashes.json` keep their paths, URLs and SHAs.

*Status on the Oasis 1 (2026-12-01): USB ADB with authentication works on the device (koa1-dev35 onwards); this report is the source analysis that preceded it.*

## 1. g_ffs's real parameters and default strings

This kernel's `drivers/usb/gadget/g_ffs.c` includes `composite.c` and `f_fs.c` directly, so the parameters are not only the three class parameters in g_ffs itself.

| Parameter | Supported here | Meaning |
|---|---|---|
| `idVendor` / `idProduct` | yes, ushort | `composite.c:50–56,1146–1149`; non-zero overrides the device descriptor; default is g_ffs's `0x1d6b:0x0105` |
| `bcdDevice` | yes, ushort | non-zero overrides the device version |
| `iManufacturer` / `iProduct` | yes, charp | UTF-8 overrides; no device identity needs to be passed |
| `iSerialNumber` | yes, charp | a serial string ID is allocated only for a non-NULL string; otherwise g_ffs uses `iSerialNumber=0` |
| `bDeviceClass` / `bDeviceSubClass` / `bDeviceProtocol` | yes, byte | g_ffs:90–95; keep the per-interface default 0; ADB's 0xff/0x42/0x01 are the interface class/subclass/protocol |
| `functions=adb` | **no** | this version has no modern `functions` parameter and no mount-name selection through it |

These composite override parameters have sysfs permission 0: they are load-time parameters and cannot be changed later under `/sys/module/g_ffs/parameters/`.

The default product is `USB Function Filesystem` and the configuration `FunctionFS`. The default manufacturer is built from the kernel sysname, release and gadget name (`composite.c:1154–1162`); **no device serial, MAC, board ID or calibration file is read**. This g_ffs has no `needs_serial`. AOSP adbd's FunctionFS string table holds only `ADB Interface`; its connection banner uses the product name/model/device and features, and the paths checked do not fill in a device serial. [AOSP USB strings](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/adb/daemon/usb.cpp), [connection banner](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/adb/adb.cpp)

## 2. The required order of module, mount and descriptors

g_ffs's module init **only registers the FunctionFS file system** (g_ffs:172–177) and does not yet register a gadget with the UDC. `functionfs_check_dev_callback()` returns 0 for the mount name, so the `adb` in `mount functionfs adb /dev/usb-ffs/adb ...` works; it is not a module parameter. `mount_single()` means this old implementation has a single instance, not the modern multi-function model.

The order that works:

1. Have the OTG/transceiver runtime objects ready, then let the ARC UDC platform driver probe successfully, loading in the checked modules.dep/runtime order.
2. Load `g_ffs.ko` so FunctionFS can be mounted. **A module being present, or insmod returning, does not replace checking that the ARC platform binding succeeded.**
3. Mount at AOSP's fixed `/dev/usb-ffs/adb` with UID/GID 2000. Old f_fs defaults to a 0500 root and 0600 endpoint files; with `uid=2000,gid=2000` adbd, which drops to shell, has DAC access. SELinux has to allow it on its own.
4. A native preflight confirms a real FunctionFS mount, ep0 and the ARC runtime, then starts adbd.
5. adbd opens ep0, writes the descriptors, then the strings. The kernel's strings handler creates ep1/ep2 and triggers **`functionfs_ready_callback → usb_composite_probe → usb_gadget_probe_driver`**; once the strings write succeeds, adbd opens the bulk endpoints and sets up the USB transport.

An important failure edge: `composite.c:1284–1299` sets the global `composite=driver` before calling the UDC probe. ARC's `arcotg_udc.c:2437–2447` returns ENODEV/EBUSY when the controller does not exist yet or already has a gadget, without entering composite bind/unbind, and a failed g_ffs ready only clears `gfs_registered`. adbd's retry every second cannot reliably repair that early failure, because the next composite probe finds the global composite set and returns EINVAL. The real UDC conditions must hold before the first strings write; endless retrying is not a substitute for ordering.

`init.duet.usb.rc` has the `duet-mount-functionfs` mount/check, `sys.duet.ffs_ready` and the boot opt-in gate. `CheckUsb()` proves the mount type and that ep0 exists; **it does not prove that ARC bound, or that adbd after dropping privileges and in its SELinux domain can open ep0**.

The configuration has at least: `USB_GADGET=m`, `USB_GADGET_ARC=y`, `USB_ARC=m`, `USB_FUNCTIONFS=m`, `USB_FUNCTIONFS_GENERIC=y`, `USB_FUNCTIONFS_ETH=n`, `USB_FUNCTIONFS_RNDIS=n`, keeping the dual-speed/OTG utilities ARC selects and the OTG transceiver runtime. The package carries only the UDC/FunctionFS closure, no mass-storage, RNDIS or other gadget that could take the UDC. The old product is `g_ffs.ko`; the modern `libcomposite.ko/usb_f_fs.ko/configfs/functions=adb` recipe does not apply.

## 3. The V2 to V1 fallback is a real code path

AOSP's `adb/daemon/usb.cpp:255–310` writes V2 first after opening ep0; when `adb_write` returns negative, it builds a 16-byte V1 header (magic1, full length, fs_count=3, hs_count=3) with the full/high-speed ADB interface and two bulk endpoints and writes the same ep0 again. [Official implementation](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/adb/daemon/usb.cpp)

Old `f_fs.c:1788–1790` accepts only `FUNCTIONFS_DESCRIPTORS_MAGIC=1`, so V2 is refused with EINVAL; `ffs_ep0_write:444–450` does not advance the READ_DESCRIPTORS state on failure, so V1 can follow. The strings come after V1; the old kernel supports strings magic 2. ADB's endpoints are fixed as ep1 OUT and ep2 IN and the interface is 0xff/0x42/0x01, matching the V1 descriptors. [AOSP paths/protocol constants](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/adb/adb.h)

The old kernel lacks the `FUNCTIONFS_ENDPOINT_ALLOC` extension, which does not block this tag: AOSP shrinks its pre-allocation after the ioctl fails and still runs with 16 KiB synchronous read/write (usb.cpp:326–351). FunctionFS AIO is not required.

`sys.usb.ffs.ready=1` is set after the descriptors/strings succeed, **before all bulk endpoints are open and the transport is registered**. It signals descriptors ready, not host enumeration, usable bulk endpoints, RSA authentication or a usable shell.

## 4. Authentication stays on; first authorisation had a real block

`adbd_auth.cpp` initialises `auth_required` to true; userdebug/eng builds allow `ALLOW_ADBD_NO_AUTH`, so at run time **`ro.adb.secure=1` must stay**. `ro.secure=1` makes the default adbd drop to shell, but `adb root` after authentication on userdebug is still a separate allowed path; the default drop is not a permanent ban on root. `initialization.mk` sets both ro properties and the USB service keeps the auth control socket. [auth](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/adb/adbd_auth.cpp), [daemon main](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/adb/daemon/main.cpp), [build conditions](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/adb/Android.mk)

The real authorisation chain:

- adbd verifies an authorised host's RSA signature against `/adb_keys` or `/data/misc/adb/adb_keys`; this work read neither.
- An unknown host's public key goes to the `adbd` local socket that init creates, to be confirmed by the framework; with no framework connection only a retry is set, never an automatic authorisation.
- AOSP 8.1 `UsbService.java:128–129` **creates UsbDeviceManager only when `/sys/class/android_usb` exists**.
- `UsbDeviceManager.java:239–243` creates UsbDebuggingManager; once ADB is enabled it connects to the reserved `adbd` socket, shows the confirmation UI and answers OK after the user allows it.
- Stock g_ffs creates no android_usb class, so with plain g_ffs the existing first-pairing UI could not be assumed to work. [UsbService](https://android.googlesource.com/platform/frameworks/base/+/android-8.1.0_r81/services/usb/java/com/android/server/usb/UsbService.java), [UsbDeviceManager](https://android.googlesource.com/platform/frameworks/base/+/android-8.1.0_r81/services/usb/java/com/android/server/usb/UsbDeviceManager.java), [UsbDebuggingManager](https://android.googlesource.com/platform/frameworks/base/+/android-8.1.0_r81/services/usb/java/com/android/server/usb/UsbDebuggingManager.java)

So without authorised keys in the public package and without framework wiring, an unknown host stays unauthorised. Never switch authentication off, embed a common public key, or fake an android_usb directory to imitate the old USB function interface.

Stock adbd has three TCP branches, all of which the USB-only build guard has to cover:

1. `daemon/main.cpp:189–198`: the service/persist adb tcp port properties.
2. `main.cpp:199–201`: the default fallback to 5555 when ep0 is missing or inaccessible; `service.adb.tcp.port=-1` **does not** stop it.
3. `drop_privileges():131–141`: a `tcp:<server_port>` smart-socket listener on the branch that keeps privileges; not the port-property branch above.

`0002-duet-adbd-usb-only.patch` and the BoardConfig switch implement these; a successful default root preflight does not replace forbidding those failure paths explicitly.

## 5. Host VID and serial

AOSP 8.1's `is_adb_interface()` matches only the interface class/subclass/protocol; the Linux, libusb and macOS back ends apply no ADB VID whitelist against `0x1d6b`, so **there is no need to borrow another vendor's VID**. Host OS device-node permissions, driver matching and Windows driver installation are outside this conclusion. [matching function](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/adb/transport_usb.cpp), [Linux back end](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/adb/client/usb_linux.cpp), [libusb back end](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/adb/client/usb_libusb.cpp)

This tag's legacy Linux back end registers an empty serial when none can be read, but the libusb back end (`usb_libusb.cpp:314–325`) returns without registering a transport when the serial is empty or unreadable, and Linux/macOS select libusb with `ADB_LIBUSB=1`. "No serial" therefore guarantees no device identity is read, but not that every host back end works.

A compatible interface is a **locally generated serial passed before loading**: a trusted RAM helper generates 16 random bytes encoded as 32 hex characters as the `iSerialNumber` load parameter, non-empty and strictly checked, never derived from the stock serial, MAC, board ID or host name, never written to the public source or archives. It is not an authentication key. On the device the adb serial follows the product and the data image (it changed when the platform was renamed to duet).

## 6. AOSP 8.1 firmware search and early restorecon

The local `hardware-research/aosp-8.1/firmware_handler.cpp` matches the official tag byte for byte. **The firmware search order is**:

1. `/etc/firmware/`
2. `/vendor/firmware/`
3. `/firmware/image/`

`ProcessFirmwareEvent():81–90` concatenates those directories with `uevent.firmware` and takes the first file that opens and fstats; a same-named file with the wrong content does not make it try the next. So the package uses reviewed relative firmware names and avoids conflicts earlier in the list. While `.booting` exists it retries every 100 ms in the same order; if nothing is found by the end of boot it writes -1 to loading. [Official firmware handler](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/init/firmware_handler.cpp)

The exact limits of restorecon:

- init's second stage `selinux_restore_context()` fixes the listed `/dev`, socket/random/properties, policy/context files and `/dev/block` before ueventd fills `/dev`; **it does not restorecon `/etc/firmware`, `/vendor/firmware` or `/firmware/image` recursively**. [init.cpp:915–941](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/init/init.cpp)
- ueventd's coldboot `RegenerateUevents()` calls `HandleFirmwareEvent()` at once, which forks; only then `ForkSubProcesses → DoRestoreCon(/sys recursive) → WaitForSubProcesses`. Coldboot's global restorecon is no synchronous guarantee before each firmware open.
- The hot-event callback also forks in `HandleFirmwareEvent()` before `DeviceHandler::HandleDeviceEvent()`, which fixes sysfs permissions and restorecons on add/change/online, so the firmware child and that restorecon can run in parallel. [ueventd.cpp:137–165,201–213,280–281](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/init/ueventd.cpp), [devices.cpp:191–207,375–379](https://android.googlesource.com/platform/system/core/+/android-8.1.0_r81/init/devices.cpp)
- The firmware handler itself does no restorecon; it opens `/sys<DEVPATH>/loading` and `data` and then looks for the firmware. The sysfs labels, firmware file labels, DAC and a real load are verified separately; a directory existing or an export succeeding is no substitute.

## What was verified

This round traced the source paths, checked the content against the official fixed tag and recorded hashes. It did not probe target modules, mount FunctionFS, write descriptors, enumerate on a host, authenticate RSA, show the first-pairing UI, check TCP listeners or load firmware; those layers were verified separately later and do not replace one another.
