// SPDX-License-Identifier: Apache-2.0
// Private interface between this port's composer and its framebuffer device,
// both loaded into SurfaceFlinger: the composer draws luma straight into the
// panel's canvas and names the changed area, instead of handing over a
// finished RGBX frame through post(). Published in
// framebuffer_device_t::reserved_proc[0].
#pragma once
#include "../epdc/Rect.h"
#include <hardware/fb.h>
#include <cstddef>
#include <cstdint>

struct DuetPanelOps {
    uint32_t magic;    // DuetPanelOpsMagic
    uint32_t version;  // 3
    // width*height luma bytes, row after row. Valid for the device's lifetime.
    uint8_t* (*canvas)(framebuffer_device_t* device, int* width, int* height);
    // The next present() must follow a composition of the whole screen.
    bool (*needsFull)(framebuffer_device_t* device);
    // The canvas inside the given screen rectangles is the new picture there.
    int (*present)(framebuffer_device_t* device, const duet::Rect* damage, size_t count);
    // Before the panel is powered down: show the sleep picture, or else the
    // grey levels of everything still in its first pass, and wait for the
    // waveform. After a picture, needsFull() is true: the next present()
    // changes what differs from the picture, without a full flash.
    void (*sleep)(framebuffer_device_t* device);
    // One line of counters for dumpsys.
    void (*describe)(framebuffer_device_t* device, char* text, int size);
    // What the next present() draws in these rectangles replaces what is there
    // rather than changing it: a window appeared or went away. The panel
    // clears them with the update that brings the new content, because GL16
    // would leave the old window showing under the new one (Panel::replaced).
    void (*replaced)(framebuffer_device_t* device, const duet::Rect* areas, size_t count);
};
constexpr uint32_t DuetPanelOpsMagic = 0x50573350;  // an arbitrary tag shared by gralloc and the composer
inline const DuetPanelOps* duetPanelOps(const framebuffer_device_t* device) {
    const auto* ops = static_cast<const DuetPanelOps*>(device->reserved_proc[0]);
    return ops && ops->magic == DuetPanelOpsMagic && ops->version == 3 ? ops : nullptr;
}
