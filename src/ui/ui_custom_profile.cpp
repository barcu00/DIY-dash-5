#include "ui.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ecu/can_profile_registry.h"
#include "logging/large_alloc.h"
#include "ui/custom_profile_page.h"
#include "ui/editor_widgets.h"

using namespace EditorWidgets;

namespace {
enum CustomAction : intptr_t {
    kCpCopy = 1,
    kCpAdd,
    kCpSave,
    kCpOpenSignal,  // + index
    kCpPrevPage = 100,
    kCpNextPage,
    kCpDone,
    kCpPrevSignal,
    kCpNextSignal,
    kCpDelete,
    kCpParameter,
    kCpKind,
    kCpTimeout,
    kCpExtended,
    kCpDlc,
    kCpByte,
    kCpType,
    kCpOrder,
    kCpBit,
    kCpInverted,
    kCpCanId,
    kCpHexKey,  // + character
};
// applyValueEntry() actions (numeric keypad).
enum CustomValue : intptr_t {
    kCvScale = 0x4300,
    kCvOffset,
    kCvMinimum,
    kCvMaximum,
};
// Hex keypad buttons, kept above any character code.
constexpr intptr_t kHexApply = 0x5001;
constexpr intptr_t kHexCancel = 0x5002;
constexpr intptr_t kHexErase = 0x5003;
constexpr std::size_t kRowsPerPage = 5U;
constexpr uint16_t kTimeouts[] = {100U, 250U, 500U, 1000U, 2000U};
const char* const kTypes[] = {"U8", "S8", "U16", "S16", "U32", "S32"};

lv_obj_t* dropdown(lv_obj_t* parent, int x, int y, int w, const char* options, uint16_t selected,
                   lv_event_cb_t callback, intptr_t action) {
    lv_obj_t* o = lv_dropdown_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, 44);
    lv_dropdown_set_options(o, options);
    lv_dropdown_set_selected(o, selected);
    darkDropdown(o);
    lv_obj_add_event_cb(o, callback, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void*>(action));
    return o;
}

lv_obj_t* toggle(lv_obj_t* parent, int x, int y, bool on, lv_event_cb_t callback, intptr_t action) {
    lv_obj_t* o = lv_switch_create(parent);
    switchStyle(o);
    lv_obj_set_pos(o, x, y + 6);
    lv_obj_set_size(o, 64, 32);
    if (on) lv_obj_add_state(o, LV_STATE_CHECKED);
    lv_obj_add_event_cb(o, callback, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void*>(action));
    return o;
}

void caption(lv_obj_t* parent, int x, int y, const char* text) {
    label(parent, text, x, y - 18, &lv_font_montserrat_12, UiTheme::muted());
}

void describe(const CustomCanProfile& p, std::size_t index, char* text, std::size_t capacity) {
    const CustomSignal& s = p.signals[index];
    const CustomFrame& f = p.frames[s.frame];
    const char* name = parameterDescriptor(static_cast<ParameterId>(s.parameter)).short_name;
    if (s.kind == CustomSignalKind::Flag)
        std::snprintf(text, capacity, "%u  0x%lX  B%u bit %u%s  %s", static_cast<unsigned>(index + 1U),
                      static_cast<unsigned long>(f.id), s.byte_offset, s.bit, s.inverted ? " inv" : "", name);
    else
        std::snprintf(text, capacity, "%u  0x%lX  B%u %s %s  %s  x%g %+g", static_cast<unsigned>(index + 1U),
                      static_cast<unsigned long>(f.id), s.byte_offset,
                      kTypes[static_cast<unsigned>(s.raw_type)], s.byte_order == ByteOrder::Big ? "BE" : "LE",
                      name, static_cast<double>(s.scale), static_cast<double>(s.offset));
}
}  // namespace

void Ui::destroyCustomProfilePage() {
    destroyLarge(custom_page_);
    custom_page_ = nullptr;
}

void Ui::createCustomProfileSettings(lv_obj_t* panel) {
    destroyCustomProfilePage();
    custom_page_ = createLarge<CustomProfilePage>();
    if (!custom_page_) {
        label(panel, "Not enough memory", 24, 24, &lv_font_montserrat_20);
        return;
    }
    custom_page_->panel = panel;
    if (custom_profile_ != nullptr) custom_page_->draft = *custom_profile_;
    renderCustomList();
}

void Ui::scheduleCustomRender(uint8_t view) {
    if (!custom_page_) return;
    if (custom_page_->pending_render == 0U) lv_async_call(customRenderAsync, nullptr);
    custom_page_->pending_render = view;
}

void Ui::customRenderAsync(void*) {
    if (!instance_ || !instance_->custom_page_) return;
    const uint8_t view = instance_->custom_page_->pending_render;
    instance_->custom_page_->pending_render = 0U;
    if (view == 1U) instance_->renderCustomList();
    else if (view == 2U) instance_->renderCustomSignal();
}

void Ui::renderCustomList() {
    CustomProfilePage& page = *custom_page_;
    lv_obj_clean(page.panel);
    numeric_binding_count_ = 0U;
    page.signal_view = false;
    const CustomCanProfile& p = page.draft;
    char text[96];

    std::snprintf(text, sizeof(text), "%s | %u signals, %u frames | %lu kbit/s%s", p.name.data(),
                  static_cast<unsigned>(p.signal_count), static_cast<unsigned>(p.frame_count),
                  static_cast<unsigned long>(p.bitrate / 1000U), page.dirty ? " | UNSAVED" : "");
    page.summary = label(page.panel, text, 0, 4, &lv_font_montserrat_16,
                         page.dirty ? UiTheme::yellow() : UiTheme::text());

    // Copy from a built-in profile (the CUSTOM entry itself is not offered).
    char options[512] = "";
    std::size_t used = 0U;
    for (std::size_t i = 0U; i < CanProfileRegistry::count(); ++i) {
        const CanProfile* profile = CanProfileRegistry::at(i);
        if (profile == nullptr || profile == CanProfileRegistry::custom()) continue;
        const int written = std::snprintf(options + used, sizeof(options) - used, "%s%s",
                                          used ? "\n" : "", profile->name);
        if (written < 0 || static_cast<std::size_t>(written) >= sizeof(options) - used) break;
        used += static_cast<std::size_t>(written);
    }
    label(page.panel, "COPY FROM", 0, 34, &lv_font_montserrat_12, UiTheme::muted());
    page.copy_dropdown = lv_dropdown_create(page.panel);
    lv_obj_set_pos(page.copy_dropdown, 0, 52);
    lv_obj_set_size(page.copy_dropdown, 270, 44);
    lv_dropdown_set_options(page.copy_dropdown, options);
    darkDropdown(page.copy_dropdown);
    button(page.panel, "COPY", 280, 52, 100, 44, customEvent, kCpCopy);
    button(page.panel, "ADD SIGNAL", 400, 52, 170, 44, customEvent, kCpAdd);
    button(page.panel, "SAVE", 590, 52, 178, 44, customEvent, kCpSave, true);

    const std::size_t pages = p.signal_count == 0U ? 1U : (p.signal_count + kRowsPerPage - 1U) / kRowsPerPage;
    if (page.list_page >= pages) page.list_page = pages - 1U;
    if (p.signal_count == 0U)
        label(page.panel, "No signals. Copy a profile or ADD SIGNAL.", 0, 120, &lv_font_montserrat_16,
              UiTheme::muted());
    for (std::size_t row = 0U; row < kRowsPerPage; ++row) {
        const std::size_t index = page.list_page * kRowsPerPage + row;
        if (index >= p.signal_count) break;
        describe(p, index, text, sizeof(text));
        lv_obj_t* item = button(page.panel, text, 0, 108 + static_cast<int>(row) * 46, 768, 42,
                                customEvent, kCpOpenSignal + static_cast<intptr_t>(index) * 0x10000);
        lv_obj_t* caption_label = lv_obj_get_child(item, 0);
        lv_obj_align(caption_label, LV_ALIGN_LEFT_MID, 12, 0);
        lv_obj_set_style_text_font(caption_label, &lv_font_montserrat_16, 0);
    }
    std::snprintf(text, sizeof(text), "%u / %u", static_cast<unsigned>(page.list_page + 1U),
                  static_cast<unsigned>(pages));
    if (pages > 1U) {
        button(page.panel, "<", 560, 340 - 44, 70, 44, customEvent, kCpPrevPage);
        label(page.panel, text, 640, 340 - 32, &lv_font_montserrat_16);
        button(page.panel, ">", 698, 340 - 44, 70, 44, customEvent, kCpNextPage);
    }
}

void Ui::renderCustomSignal() {
    CustomProfilePage& page = *custom_page_;
    CustomCanProfile& p = page.draft;
    if (page.signal >= p.signal_count) {
        renderCustomList();
        return;
    }
    lv_obj_clean(page.panel);
    numeric_binding_count_ = 0U;
    page.signal_view = true;
    const CustomSignal& s = p.signals[page.signal];
    const CustomFrame& f = p.frames[s.frame];
    char text[64];

    // Parameter list: every parameter by short name.
    char* names = static_cast<char*>(allocateLarge(4096U));
    if (names != nullptr) {
        std::size_t used = 0U;
        for (std::size_t i = 0U; i < parameterCount(); ++i) {
            const int written = std::snprintf(names + used, 4096U - used, "%s%s", i ? "\n" : "",
                                              parameterDescriptor(static_cast<ParameterId>(i)).short_name);
            if (written < 0 || static_cast<std::size_t>(written) >= 4096U - used) break;
            used += static_cast<std::size_t>(written);
        }
        caption(page.panel, 0, 22, "PARAMETER");
        page.parameter = dropdown(page.panel, 0, 22, 300, names, s.parameter, customEvent, kCpParameter);
        releaseLarge(names);
    }
    caption(page.panel, 312, 22, "KIND");
    page.kind = dropdown(page.panel, 312, 22, 140, "VALUE\nFLAG",
                         s.kind == CustomSignalKind::Flag ? 1U : 0U, customEvent, kCpKind);
    uint16_t timeout = 2U;
    for (uint16_t i = 0U; i < 5U; ++i) if (kTimeouts[i] == s.timeout_ms) timeout = i;
    caption(page.panel, 464, 22, "TIMEOUT");
    page.timeout = dropdown(page.panel, 464, 22, 140, "100 ms\n250 ms\n500 ms\n1000 ms\n2000 ms", timeout,
                            customEvent, kCpTimeout);
    button(page.panel, "DELETE", 616, 22, 152, 44, customEvent, kCpDelete);

    caption(page.panel, 0, 100, "CAN ID (HEX)");
    std::snprintf(text, sizeof(text), "0x%lX", static_cast<unsigned long>(f.id));
    button(page.panel, text, 0, 100, 190, 44, customEvent, kCpCanId);
    caption(page.panel, 202, 100, "29-BIT");
    page.extended = toggle(page.panel, 202, 100, f.extended, customEvent, kCpExtended);
    caption(page.panel, 290, 100, "DLC");
    page.dlc = dropdown(page.panel, 290, 100, 90, "1\n2\n3\n4\n5\n6\n7\n8", static_cast<uint16_t>(f.dlc - 1U),
                        customEvent, kCpDlc);
    caption(page.panel, 392, 100, "BYTE");
    page.byte = dropdown(page.panel, 392, 100, 90, "0\n1\n2\n3\n4\n5\n6\n7", s.byte_offset, customEvent, kCpByte);
    caption(page.panel, 494, 100, "TYPE");
    page.type = dropdown(page.panel, 494, 100, 130, "U8\nS8\nU16\nS16\nU32\nS32",
                         static_cast<uint16_t>(s.raw_type), customEvent, kCpType);
    caption(page.panel, 636, 100, "BYTE ORDER");
    page.order = dropdown(page.panel, 636, 100, 132, "LITTLE\nBIG", s.byte_order == ByteOrder::Big ? 1U : 0U,
                          customEvent, kCpOrder);

    if (s.kind == CustomSignalKind::Flag) {
        char bits[160] = "";
        std::size_t used = 0U;
        for (int i = 0; i < 32; ++i)
            used += static_cast<std::size_t>(std::snprintf(bits + used, sizeof(bits) - used, "%s%d", i ? "\n" : "", i));
        caption(page.panel, 0, 178, "BIT");
        page.bit = dropdown(page.panel, 0, 178, 120, bits, s.bit, customEvent, kCpBit);
        caption(page.panel, 140, 178, "ACTIVE WHEN 0");
        page.inverted = toggle(page.panel, 140, 178, s.inverted, customEvent, kCpInverted);
        label(page.panel, "A flag is ON when the bit is 1 (or 0 with ACTIVE WHEN 0).", 260, 190,
              &lv_font_montserrat_12, UiTheme::muted());
    } else {
        const struct { const char* title; float value; intptr_t action; } fields[] = {
            {"SCALE", s.scale, kCvScale}, {"OFFSET", s.offset, kCvOffset},
            {"MIN", s.minimum, kCvMinimum}, {"MAX", s.maximum, kCvMaximum}};
        for (int i = 0; i < 4; ++i) {
            caption(page.panel, i * 194, 178, fields[i].title);
            std::snprintf(text, sizeof(text), "%g", static_cast<double>(fields[i].value));
            button(page.panel, text, i * 194, 178, 182, 44, customEvent, fields[i].action);
        }
        label(page.panel, "Value = raw x SCALE + OFFSET; values outside MIN..MAX are ignored.", 0, 230,
              &lv_font_montserrat_12, UiTheme::muted());
    }

    std::snprintf(text, sizeof(text), "SIGNAL %u / %u", static_cast<unsigned>(page.signal + 1U),
                  static_cast<unsigned>(p.signal_count));
    button(page.panel, "< PREV", 0, 290, 150, 50, customEvent, kCpPrevSignal);
    label(page.panel, text, 170, 306, &lv_font_montserrat_16);
    button(page.panel, "NEXT >", 380, 290, 150, 50, customEvent, kCpNextSignal);
    button(page.panel, "DONE", 590, 290, 178, 50, customEvent, kCpDone, true);
}

void Ui::openHexEntry() {
    CustomProfilePage& page = *custom_page_;
    const CustomCanProfile& p = page.draft;
    const CustomFrame& f = p.frames[p.signals[page.signal].frame];
    if (auxiliary_screen_) return;
    std::snprintf(page.hex.data(), page.hex.size(), "%lX", static_cast<unsigned long>(f.id));
    auxiliary_return_ = lv_scr_act();
    auxiliary_screen_ = lv_obj_create(nullptr);
    styleScreen(auxiliary_screen_);
    label(auxiliary_screen_, f.extended ? "CAN ID (29-BIT, HEX)" : "CAN ID (11-BIT, HEX)", 20, 14,
          &lv_font_montserrat_24);
    label(auxiliary_screen_, f.extended ? "Range: 0 to 1FFFFFFF" : "Range: 0 to 7FF", 20, 53,
          &lv_font_montserrat_14, UiTheme::muted());
    page.hex_text = label(auxiliary_screen_, page.hex.data(), 20, 80, &lv_font_montserrat_32);
    const char* keys = "0123456789ABCDEF";
    for (int i = 0; i < 16; ++i) {
        char key[2] = {keys[i], '\0'};
        lv_obj_t* k = button(auxiliary_screen_, key, 20 + (i % 6) * 128, 142 + (i / 6) * 70, 118, 60,
                             customEvent, kCpHexKey + keys[i] * 0x10000);
        lv_obj_set_style_text_font(lv_obj_get_child(k, 0), &lv_font_montserrat_24, 0);
    }
    button(auxiliary_screen_, "<", 20 + 4 * 128, 142 + 2 * 70, 246, 60, customEvent, kHexErase);
    button(auxiliary_screen_, "CANCEL", 20, 420, 180, 48, customEvent, kHexCancel);
    button(auxiliary_screen_, "APPLY", 590, 420, 190, 48, customEvent, kHexApply, true);
    update_policy_.activate(UiActivity::TileEditor);
    lv_scr_load(auxiliary_screen_);
}

void Ui::applyValueEntry(intptr_t action, float value) {
    if (!custom_page_ || custom_page_->signal >= custom_page_->draft.signal_count) return;
    CustomSignal& s = custom_page_->draft.signals[custom_page_->signal];
    if (action == kCvScale) s.scale = value;
    else if (action == kCvOffset) s.offset = value;
    else if (action == kCvMinimum) s.minimum = value;
    else if (action == kCvMaximum) s.maximum = value;
    else return;
    custom_page_->dirty = true;
    scheduleCustomRender(2U);
}

const CustomCanProfile* Ui::takeCustomProfileSave() {
    if (!custom_save_requested_ || !custom_page_) return nullptr;
    custom_save_requested_ = false;
    return &custom_page_->draft;
}

void Ui::completeCustomProfileSave(bool saved) {
    if (!custom_page_) return;
    if (saved) custom_page_->dirty = false;
    showSettingsMessage(saved ? "SAVED - select CUSTOM in DATA & CAN" : "SAVE ERROR");
    scheduleCustomRender(custom_page_->signal_view ? 2U : 1U);
}

void Ui::customEvent(lv_event_t* event) {
    if (!instance_ || !instance_->custom_page_) return;
    Ui* self = instance_;
    CustomProfilePage& page = *self->custom_page_;
    CustomCanProfile& p = page.draft;
    const intptr_t raw = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    const intptr_t action = raw & 0xFFFF;
    const intptr_t argument = raw >> 16;
    lv_obj_t* target = lv_event_get_target(event);
    CustomSignal* s = page.signal < p.signal_count ? &p.signals[page.signal] : nullptr;

    if (raw == kHexCancel) {
        self->closeAuxiliary();
        return;
    }
    if (raw == kHexErase) {
        const std::size_t length = std::strlen(page.hex.data());
        if (length > 0U) page.hex[length - 1U] = '\0';
        if (page.hex_text) lv_label_set_text(page.hex_text, page.hex.data());
        return;
    }
    if (raw == kHexApply) {
        if (s == nullptr) return;
        const bool extended = p.frames[s->frame].extended;
        const unsigned long id = std::strtoul(page.hex.data(), nullptr, 16);
        if (page.hex[0] == '\0' || id > (extended ? 0x1FFFFFFFUL : 0x7FFUL)) return;
        self->closeAuxiliary();
        if (!moveCustomSignal(p, page.signal, static_cast<uint32_t>(id), extended))
            self->showSettingsMessage("16 FRAMES MAXIMUM");
        page.dirty = true;
        self->scheduleCustomRender(2U);
        return;
    }
    if (action == kCpHexKey) {
        const std::size_t length = std::strlen(page.hex.data());
        if (length < 8U) {
            page.hex[length] = static_cast<char>(argument);
            page.hex[length + 1U] = '\0';
        }
        if (page.hex_text) lv_label_set_text(page.hex_text, page.hex.data());
        return;
    }

    switch (action) {
        case kCpCopy: {
            const uint16_t selected = lv_dropdown_get_selected(page.copy_dropdown);
            std::size_t seen = 0U;
            for (std::size_t i = 0U; i < CanProfileRegistry::count(); ++i) {
                const CanProfile* profile = CanProfileRegistry::at(i);
                if (profile == nullptr || profile == CanProfileRegistry::custom()) continue;
                if (seen++ != selected) continue;
                const std::size_t skipped = copyProfileToCustom(*profile, p);
                page.dirty = true;
                page.list_page = 0U;
                char text[48];
                std::snprintf(text, sizeof(text), skipped ? "COPIED, %u SKIPPED" : "COPIED%.0u",
                              static_cast<unsigned>(skipped));
                self->showSettingsMessage(text);
                break;
            }
            self->scheduleCustomRender(1U);
            return;
        }
        case kCpAdd:
            if (!addCustomSignal(p, p.signal_count ? p.signal_count - 1U : 0U)) {
                self->showSettingsMessage("LIMIT REACHED");
                return;
            }
            page.dirty = true;
            page.signal = p.signal_count - 1U;
            self->scheduleCustomRender(2U);
            return;
        case kCpSave: {
            char error[64];
            if (!validateCustomProfile(p, error, sizeof(error))) {
                self->showSettingsMessage(error);
                return;
            }
            self->custom_save_requested_ = true;
            return;
        }
        case kCpOpenSignal:
            page.signal = static_cast<std::size_t>(argument);
            self->scheduleCustomRender(2U);
            return;
        case kCpPrevPage:
            if (page.list_page > 0U) --page.list_page;
            self->scheduleCustomRender(1U);
            return;
        case kCpNextPage:
            ++page.list_page;
            self->scheduleCustomRender(1U);
            return;
        case kCpDone:
            self->scheduleCustomRender(1U);
            return;
        case kCpPrevSignal:
            if (page.signal > 0U) --page.signal;
            self->scheduleCustomRender(2U);
            return;
        case kCpNextSignal:
            if (page.signal + 1U < p.signal_count) ++page.signal;
            self->scheduleCustomRender(2U);
            return;
        case kCpDelete:
            removeCustomSignal(p, page.signal);
            page.dirty = true;
            if (page.signal >= p.signal_count && page.signal > 0U) --page.signal;
            self->scheduleCustomRender(p.signal_count ? 2U : 1U);
            return;
        case kCpCanId:
            self->openHexEntry();
            return;
        default:
            break;
    }
    if (s == nullptr) return;
    const uint16_t selected = lv_obj_check_type(target, &lv_dropdown_class) ? lv_dropdown_get_selected(target) : 0U;
    const bool checked = lv_obj_has_state(target, LV_STATE_CHECKED);
    bool rerender = false;
    switch (action) {
        case kCpParameter: s->parameter = static_cast<uint8_t>(selected); break;
        case kCpKind:
            s->kind = selected == 1U ? CustomSignalKind::Flag : CustomSignalKind::Value;
            rerender = true;
            break;
        case kCpTimeout: s->timeout_ms = kTimeouts[selected < 5U ? selected : 2U]; break;
        case kCpExtended: {
            const uint32_t id = p.frames[s->frame].id;
            if (!moveCustomSignal(p, page.signal, checked ? id : (id & 0x7FFU), checked))
                self->showSettingsMessage("16 FRAMES MAXIMUM");
            rerender = true;
            break;
        }
        case kCpDlc: p.frames[s->frame].dlc = static_cast<uint8_t>(selected + 1U); break;
        case kCpByte: s->byte_offset = static_cast<uint8_t>(selected); break;
        case kCpType: s->raw_type = static_cast<RawType>(selected); break;
        case kCpOrder: s->byte_order = selected == 1U ? ByteOrder::Big : ByteOrder::Little; break;
        case kCpBit: s->bit = static_cast<uint8_t>(selected); break;
        case kCpInverted: s->inverted = checked; break;
        case kCvScale:
        case kCvOffset:
        case kCvMinimum:
        case kCvMaximum: {
            const float value = action == kCvScale ? s->scale : action == kCvOffset ? s->offset
                              : action == kCvMinimum ? s->minimum : s->maximum;
            const char* title = action == kCvScale ? "SCALE" : action == kCvOffset ? "OFFSET"
                              : action == kCvMinimum ? "MINIMUM" : "MAXIMUM";
            self->openValueEntry(action, title, value, -1000000.0f, 1000000.0f, 6U, "");
            return;
        }
        default:
            return;
    }
    page.dirty = true;
    if (rerender) self->scheduleCustomRender(2U);
}
