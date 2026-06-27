#pragma once
// ASUS Aura USB protocol for ROG laptop keyboards
// Uses libusb-1.0 with kernel driver detach (same approach as rogauracore)
// Protocol reference: https://github.com/wroberts/rogauracore

#include <libusb-1.0/libusb.h>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <cstdio>

// ASUS vendor ID
static constexpr uint16_t ASUS_VID = 0x0B05;

// Known product IDs for ROG/TUF N-KEY devices
static const uint16_t ASUS_KNOWN_PIDS[] = {
    0x1854, // GL553 / GL753
    0x1869, // GL503 / FX503 / GL703
    0x1866, // GL504 / GL533 / GX501 / GM501
    0x18C6, // Lightbar (ROG Z13)
    0x19B6, // GA503 / GA401 / ROG Strix (this device)
    0x1A30, // GZ302EA / ROG Flow Z13 2025
    0x1B4C, // G513 / G733 2021+
};
static constexpr int NUM_ASUS_PIDS = (int)(sizeof(ASUS_KNOWN_PIDS) / sizeof(ASUS_KNOWN_PIDS[0]));

// Packet length rogauracore uses (17 bytes via control transfer)
static constexpr int MSG_LEN = 17;

// Animation modes
enum class AuraMode : uint8_t {
    Static     = 0x00,
    Breathing  = 0x01,
    ColorCycle = 0x02,
    Rainbow    = 0x03,
    Strobe     = 0x0A,
};

// USB control transfer parameters (HID Set_Report)
static constexpr uint8_t  USB_BMREQ   = 0x21; // Host→Device, Class, Interface
static constexpr uint8_t  USB_BREQ    = 9;    // HID Set_Report
static constexpr uint16_t USB_WVALUE  = 0x035D; // Report type=Feature(3), Report ID=0x5D
static constexpr uint16_t USB_WINDEX  = 0;    // Interface 0
static constexpr uint32_t USB_TIMEOUT = 0;    // No timeout

// Build a 17-byte mode packet
inline std::vector<uint8_t> build_set_mode(
    AuraMode mode,
    uint8_t r, uint8_t g, uint8_t b,
    uint8_t speed = 0xEB)
{
    std::vector<uint8_t> m(MSG_LEN, 0);
    m[0] = 0x5D; // Report ID
    m[1] = 0xB3; // Command: set mode
    m[2] = 0x00; // zone (keyboard)
    m[3] = static_cast<uint8_t>(mode);
    m[4] = r;
    m[5] = g;
    m[6] = b;
    m[7] = speed;
    return m;
}

inline std::vector<uint8_t> build_set()
{
    std::vector<uint8_t> m(MSG_LEN, 0);
    m[0] = 0x5D;
    m[1] = 0xB5;
    return m;
}

inline std::vector<uint8_t> build_apply()
{
    std::vector<uint8_t> m(MSG_LEN, 0);
    m[0] = 0x5D;
    m[1] = 0xB4;
    return m;
}

inline std::vector<uint8_t> build_brightness(uint8_t level)
{
    std::vector<uint8_t> m(MSG_LEN, 0);
    m[0] = 0x5A;
    m[1] = 0xBA;
    m[2] = 0xC5;
    m[3] = 0xC4;
    m[4] = level;
    return m;
}

inline std::vector<uint8_t> build_initialize()
{
    // "ASUS Tech.Inc." handshake on report 0x5A
    std::vector<uint8_t> m(MSG_LEN, 0);
    m[0]  = 0x5A;
    m[1]  = 0x41; // A
    m[2]  = 0x53; // S
    m[3]  = 0x55; // U
    m[4]  = 0x53; // S
    m[5]  = 0x20; // ' '
    m[6]  = 0x54; // T
    m[7]  = 0x65; // e
    m[8]  = 0x63; // c
    m[9]  = 0x68; // h
    m[10] = 0x2E; // .
    m[11] = 0x49; // I
    m[12] = 0x6E; // n
    m[13] = 0x63; // c
    m[14] = 0x2E; // .
    m[15] = 0x00;
    return m;
}

// ── Device handle ───────────────────────────────────────────────────────────

struct AuraDevice {
    libusb_context*       ctx    = nullptr;
    libusb_device_handle* handle = nullptr;
    uint16_t              pid    = 0;
    int                   iface  = 0;  // claimed interface number
    std::string           name;

    bool is_open() const { return handle != nullptr; }
};

// Send one HID Set_Report control transfer
inline bool aura_send(AuraDevice& dev, std::vector<uint8_t>& pkt)
{
    if (!dev.handle) return false;
    int ret = libusb_control_transfer(
        dev.handle,
        USB_BMREQ,
        USB_BREQ,
        USB_WVALUE,
        static_cast<uint16_t>(dev.iface),
        pkt.data(),
        static_cast<uint16_t>(pkt.size()),
        USB_TIMEOUT
    );
    if (ret < 0) {
        fprintf(stderr, "aura_send: %s\n", libusb_error_name(ret));
        return false;
    }
    return true;
}

// Find and open the first matching ASUS keyboard
inline AuraDevice aura_open()
{
    AuraDevice dev;

    if (libusb_init(&dev.ctx) < 0) {
        fprintf(stderr, "aura_open: libusb_init failed\n");
        return dev;
    }

    libusb_device** list = nullptr;
    ssize_t count = libusb_get_device_list(dev.ctx, &list);
    if (count < 0) {
        fprintf(stderr, "aura_open: get_device_list failed\n");
        libusb_exit(dev.ctx);
        dev.ctx = nullptr;
        return dev;
    }

    libusb_device* found = nullptr;
    for (ssize_t i = 0; i < count && !found; ++i) {
        struct libusb_device_descriptor desc;
        if (libusb_get_device_descriptor(list[i], &desc) < 0) continue;
        if (desc.idVendor != ASUS_VID) continue;
        for (int j = 0; j < NUM_ASUS_PIDS; ++j) {
            if (desc.idProduct == ASUS_KNOWN_PIDS[j]) {
                found = list[i];
                dev.pid = desc.idProduct;
                break;
            }
        }
    }

    if (!found) {
        fprintf(stderr, "aura_open: no ASUS keyboard found\n");
        libusb_free_device_list(list, 1);
        libusb_exit(dev.ctx);
        dev.ctx = nullptr;
        return dev;
    }

    int ret = libusb_open(found, &dev.handle);
    libusb_free_device_list(list, 1);

    if (ret < 0) {
        fprintf(stderr, "aura_open: libusb_open: %s\n", libusb_error_name(ret));
        libusb_exit(dev.ctx);
        dev.ctx = nullptr;
        dev.handle = nullptr;
        return dev;
    }

    // Detach the hid-asus kernel driver so we can claim the interface
    ret = libusb_set_auto_detach_kernel_driver(dev.handle, 1);
    if (ret < 0)
        fprintf(stderr, "aura_open: auto_detach: %s (continuing)\n", libusb_error_name(ret));

    // Get config descriptor to find interface number
    struct libusb_config_descriptor* cfg = nullptr;
    ret = libusb_get_active_config_descriptor(found, &cfg);
    if (ret < 0 || !cfg || cfg->bNumInterfaces == 0) {
        fprintf(stderr, "aura_open: get_config_descriptor: %s\n",
                ret < 0 ? libusb_error_name(ret) : "no interfaces");
        libusb_close(dev.handle);
        libusb_exit(dev.ctx);
        dev.handle = nullptr;
        dev.ctx    = nullptr;
        return dev;
    }

    dev.iface = cfg->interface[0].altsetting[0].bInterfaceNumber;
    libusb_free_config_descriptor(cfg);

    ret = libusb_claim_interface(dev.handle, dev.iface);
    if (ret < 0) {
        fprintf(stderr, "aura_open: claim_interface %d: %s\n", dev.iface, libusb_error_name(ret));
        libusb_close(dev.handle);
        libusb_exit(dev.ctx);
        dev.handle = nullptr;
        dev.ctx    = nullptr;
        return dev;
    }

    return dev;
}

inline void aura_close(AuraDevice& dev)
{
    if (dev.handle) {
        libusb_release_interface(dev.handle, dev.iface);
        libusb_close(dev.handle);
        dev.handle = nullptr;
    }
    if (dev.ctx) {
        libusb_exit(dev.ctx);
        dev.ctx = nullptr;
    }
}

// Full color apply sequence
inline bool aura_apply_color(
    AuraDevice& dev,
    AuraMode mode,
    uint8_t r, uint8_t g, uint8_t b,
    uint8_t speed = 0xEB)
{
    auto pkt = build_set_mode(mode, r, g, b, speed);
    bool ok  = aura_send(dev, pkt);
    if (ok) {
        auto s = build_set();
        aura_send(dev, s);
        auto a = build_apply();
        ok = aura_send(dev, a);
    }
    return ok;
}

inline bool aura_initialize(AuraDevice& dev)
{
    auto pkt = build_initialize();
    return aura_send(dev, pkt);
}

inline bool aura_apply_brightness(AuraDevice& dev, uint8_t level)
{
    auto pkt = build_brightness(level);
    return aura_send(dev, pkt);
}
