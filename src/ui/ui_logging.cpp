#include "ui.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "logging/large_alloc.h"
#include "ui/editor_widgets.h"
#include "ui/logging_page.h"
#include "ui/parameter_options.h"
#include "ui/unit_presenter.h"

using namespace EditorWidgets;

namespace {
enum LoggingAction : intptr_t {
    kLogRecord = 1,
    kLogAuto,
    kLogCombine,
    kLogFirst,
    kLogSecond,
    kLogTrigger,
    kLogComparator,
    kLogStopDelay,
    kLogOpenList,
    kLogListPrevious,
    kLogListNext,
    kLogListAll,
    kLogListNone,
    kLogListDefault,
    kLogListDone,
    kLogListToggle,
    kLogListShowAll,
};
constexpr std::size_t kListRows = 7U;
constexpr std::size_t kListPerPage = 14U;

lv_obj_t* card(lv_obj_t* parent, int x, int y, int w, int h, const char* title) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, UiTheme::panel(), 0);
    lv_obj_set_style_border_color(o, UiTheme::border(), 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_radius(o, 10, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    if (title[0] != '\0') label(o, title, 16, 12, &lv_font_montserrat_12, UiTheme::muted());
    return o;
}

void setText(lv_obj_t* object, const char* text) {
    if (object && std::strcmp(lv_label_get_text(object), text) != 0)
        lv_label_set_text(object, text);
}

lv_obj_t* dropdown(lv_obj_t* parent, int x, int y, int w, const char* options,
                   lv_event_cb_t callback, intptr_t action) {
    lv_obj_t* o = lv_dropdown_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, 44);
    lv_dropdown_set_options(o, options);
    darkDropdown(o);
    lv_obj_add_event_cb(o, callback, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void*>(action));
    return o;
}

const char* errorText(LogError error) {
    switch (error) {
        case LogError::NoCard: return "No TF card - insert a FAT32 card";
        case LogError::OpenFailed: return "Cannot create a log file on the card";
        case LogError::WriteFailed: return "Write error - log stopped, check the card";
        case LogError::NoParameters: return "No parameters selected";
        case LogError::OutOfMemory: return "Not enough memory to start the log";
        case LogError::None: break;
    }
    return "";
}

uint8_t thresholdDecimals(ParameterId parameter) {
    return parameterDescriptor(parameter).default_decimals == 0U ? 0U : 1U;
}
}  // namespace

void Ui::destroyLoggingPage() {
    destroyLarge(logging_page_);
    logging_page_ = nullptr;
}

void Ui::createLoggingSettings(lv_obj_t* panel) {
    destroyLoggingPage();
    if (!logger_) {
        label(panel, "Logging unavailable", 24, 24, &lv_font_montserrat_20);
        return;
    }
    logging_page_ = createLarge<LoggingPage>();
    if (!logging_page_) {
        label(panel, "Not enough memory", 24, 24, &lv_font_montserrat_20);
        return;
    }
    logging_page_->panel = panel;
    renderLoggingMain();
}

void Ui::renderLoggingMain() {
    LoggingPage& page = *logging_page_;
    lv_obj_clean(page.panel);
    numeric_binding_count_ = 0U;
    page.list_view = false;
    page.list_boxes.fill(nullptr);
    page.list_page_label = nullptr;
    const LogSettings& settings = logger_->settings();
    if(settings.combine==LogSettings::Combine::Single) page.edit_second=false;
    const auto trigger=page.edit_second?settings.second_trigger:settings.trigger;
    const auto comparator=page.edit_second?settings.second_comparator:settings.comparator;
    const auto thresholdValue=page.edit_second?settings.second_threshold:settings.threshold_native;
    const UnitSettings& units = settingsConfig().units;

    lv_obj_t* sd = card(page.panel, 0, 0, 468, 120, "TF CARD");
    page.card_state = label(sd, "", 16, 34, &lv_font_montserrat_24);
    page.card_detail = label(sd, "", 16, 78, &lv_font_montserrat_12, UiTheme::muted());
    lv_obj_set_width(page.card_detail, 436);
    lv_label_set_long_mode(page.card_detail, LV_LABEL_LONG_DOT);

    lv_obj_t* record = card(page.panel, 480, 0, 288, 120, "LOG");
    page.record_button = button(record, "", 16, 34, 256, 52, loggingEvent, kLogRecord, true);
    page.record_label = lv_obj_get_child(page.record_button, 0);
    lv_obj_set_style_text_font(page.record_label, &lv_font_montserrat_20, 0);
    page.record_state = label(record, "", 16, 94, &lv_font_montserrat_12, UiTheme::muted());

    lv_obj_t* automatic = card(page.panel, 0, 132, 768, 140, "AUTO START");
    page.auto_switch = lv_switch_create(automatic);
    switchStyle(page.auto_switch);
    lv_obj_set_pos(page.auto_switch, 16, 40);
    lv_obj_set_size(page.auto_switch, 64, 32);
    if (settings.auto_start) lv_obj_add_state(page.auto_switch, LV_STATE_CHECKED);
    lv_obj_add_event_cb(page.auto_switch, loggingEvent, LV_EVENT_VALUE_CHANGED,
                        reinterpret_cast<void*>(kLogAuto));
    label(automatic,page.edit_second?"CONDITION B":"CONDITION A",100,18,&lv_font_montserrat_12,UiTheme::muted());

    // Trigger parameter: the parameters of the current source.
    const ParameterOptionList options =
        ParameterOptions::build(settingsConfig().data_source, active_profile_, trigger);
    page.trigger_count = 0U;
    uint16_t selected = 0U;
    for (std::size_t i = 0U; i < options.count() && page.trigger_count < page.trigger_options.size(); ++i) {
        if (options.parameterAt(i) == trigger) selected = static_cast<uint16_t>(page.trigger_count);
        page.trigger_options[page.trigger_count++] = options.parameterAt(i);
    }
    char* text = static_cast<char*>(allocateLarge(4096U));
    if (text != nullptr && options.write(text, 4096U)) {
        page.trigger_dropdown = dropdown(automatic, 100, 36, 250, text, loggingEvent, kLogTrigger);
        lv_dropdown_set_selected(page.trigger_dropdown, selected);
    }
    releaseLarge(text);
    page.comparator_dropdown = dropdown(automatic, 360, 36, 76, ">\n<", loggingEvent, kLogComparator);
    lv_dropdown_set_selected(page.comparator_dropdown,
                             comparator == LogComparator::Below ? 1U : 0U);

    const PresentedValue threshold =
        UnitPresenter::present(trigger, thresholdValue, units);
    const uint8_t decimals = thresholdDecimals(trigger);
    page.threshold_field = field(automatic, 446, 32, 170, -99999, 999999,
                                 static_cast<int32_t>(std::lround(threshold.value * (decimals ? 10.0f : 1.0f))));
    bindNumeric(page.threshold_field, "TRIGGER THRESHOLD", -9999.0f, 99999.0f, decimals,
                threshold.unit);

    label(automatic, "STOP AFTER", 630, 18, &lv_font_montserrat_12, UiTheme::muted());
    page.stop_dropdown = dropdown(automatic, 630, 36, 122, "5 s\n10 s\n30 s\n60 s\n120 s",
                                  loggingEvent, kLogStopDelay);
    for (std::size_t i = 0U; i < LogSettings::kStopDelays.size(); ++i)
        if (LogSettings::kStopDelays[i] == settings.stop_delay_s)
            lv_dropdown_set_selected(page.stop_dropdown, static_cast<uint16_t>(i));
    auto* mode=dropdown(automatic,100,88,164,"A only\nA AND B\nA OR B",loggingEvent,kLogCombine);
    lv_dropdown_set_selected(mode,unsigned(settings.combine));
    if(settings.combine!=LogSettings::Combine::Single) {
        button(automatic,"EDIT A",276,88,110,44,loggingEvent,kLogFirst,!page.edit_second);
        button(automatic,"EDIT B",394,88,110,44,loggingEvent,kLogSecond,page.edit_second);
        const auto other=page.edit_second?settings.trigger:settings.second_trigger;
        const auto op=page.edit_second?settings.comparator:settings.second_comparator;
        const auto v=UnitPresenter::present(other,page.edit_second?settings.threshold_native:settings.second_threshold,units);
        char hint[80];
        std::snprintf(hint,sizeof hint,"%s: %s %s %.1f %s",page.edit_second?"A":"B",
            parameterDescriptor(other).short_name,op==LogComparator::Above?">":"<",double(v.value),v.unit);
        auto* summary=label(automatic,hint,516,102,&lv_font_montserrat_12,UiTheme::muted());
        lv_obj_set_width(summary,236);
        lv_label_set_long_mode(summary,LV_LABEL_LONG_DOT);
    } else label(automatic,"Select AND or OR to add a second condition.",280,102,&lv_font_montserrat_12,UiTheme::muted());

    lv_obj_t* parameters = card(page.panel, 0, 284, 768, 64, "");
    label(parameters, "PARAMETERS", 16, 25, &lv_font_montserrat_12, UiTheme::muted());
    page.parameters_summary = label(parameters, "", 120, 22, &lv_font_montserrat_16);
    button(parameters, "SELECT", 612, 10, 140, 44, loggingEvent, kLogOpenList);

    refreshLoggingSettings();
}

void Ui::refreshLoggingSettings() {
    if (!logger_ || !logging_page_ || logging_page_->list_view) return;
    LoggingPage& page = *logging_page_;
    const LoggerStatus& status = logger_->status();
    const LogSettings& settings = logger_->settings();
    char text[128];

    if (status.card) {
        if(status.free_bytes<100000000ULL)
            std::snprintf(text,sizeof text,"READY  %.1f MB free",double(status.free_bytes)/1e6);
        else std::snprintf(text,sizeof text,"READY  %.1f GB free",double(status.free_bytes)/1e9);
        setText(page.card_state, text);
        lv_obj_set_style_text_color(page.card_state, UiTheme::text(), 0);
    } else {
        setText(page.card_state, "NO CARD");
        lv_obj_set_style_text_color(page.card_state, UiTheme::muted(), 0);
    }
    if (status.error != LogError::None) {
        setText(page.card_detail, errorText(status.error));
        lv_obj_set_style_text_color(page.card_detail, UiTheme::red(), 0);
    } else {
        std::snprintf(text, sizeof(text), "%s%s | CSV 20 Hz in /logs",
                      status.file[0] ? "Last file " : "No log yet",
                      status.file.data());
        setText(page.card_detail, text);
        lv_obj_set_style_text_color(page.card_detail, UiTheme::muted(), 0);
    }

    setText(page.record_label, status.recording ? "STOP LOG" : "START LOG");
    lv_obj_set_style_bg_color(page.record_button,
                              status.recording ? UiTheme::red() : UiTheme::accent(), 0);
    if (status.recording) {
        const uint32_t seconds = status.elapsed_ms / 1000U;
        std::snprintf(text, sizeof(text), "REC %s  %u:%02u  %u rows",
                      status.file.data(), static_cast<unsigned>(seconds / 60U),
                      static_cast<unsigned>(seconds % 60U), static_cast<unsigned>(status.rows));
        setText(page.record_state, text);
        lv_obj_set_style_text_color(page.record_state, UiTheme::red(), 0);
    } else {
        setText(page.record_state, settings.auto_start ? "Waiting for the start condition"
                                                       : "Stopped");
        lv_obj_set_style_text_color(page.record_state, UiTheme::muted(), 0);
    }

    const LogParameterList available = LogParameterList::build(
        settingsConfig().data_source, active_profile_, settingsConfig().racechrono.enabled);
    if (settings.custom_selection)
        std::snprintf(text, sizeof(text), "%u selected by hand",
                      static_cast<unsigned>(settings.selectedCount()));
    else
        std::snprintf(text, sizeof(text), "All available: %u %s, %u RC, %u ODO",
                      static_cast<unsigned>(available.countOf(LogSource::Engine)),
                      settingsConfig().data_source == DataSource::Demo ? "DEMO" : "CAN",
                      static_cast<unsigned>(available.countOf(LogSource::RaceChrono)),
                      static_cast<unsigned>(available.countOf(LogSource::Odometer)));
    setText(page.parameters_summary, text);
}

void Ui::applyLoggingThreshold() {
    if (!logger_ || !logging_page_ || !logging_page_->threshold_field) return;
    LogSettings settings = logger_->settings();
    const auto trigger=logging_page_->edit_second?settings.second_trigger:settings.trigger;
    const uint8_t decimals = thresholdDecimals(trigger);
    const float presented = lv_spinbox_get_value(logging_page_->threshold_field) /
                            (decimals ? 10.0f : 1.0f);
    (logging_page_->edit_second?settings.second_threshold:settings.threshold_native) =
        UnitPresenter::toNative(trigger, presented, settingsConfig().units);
    logger_->setSettings(settings);
    refreshNumericFields();
}

void Ui::renderLoggingList() {
    LoggingPage& page = *logging_page_;
    lv_obj_clean(page.panel);
    numeric_binding_count_ = 0U;
    page.list_view = true;
    page.card_state = page.card_detail = page.record_button = page.record_label = nullptr;
    page.record_state = page.auto_switch = page.trigger_dropdown = nullptr;
    page.comparator_dropdown = page.threshold_field = page.stop_dropdown = nullptr;
    page.parameters_summary = nullptr;
    const LogSettings& settings = logger_->settings();
    page.available = LogParameterList::build(settingsConfig().data_source, active_profile_,
                                             settingsConfig().racechrono.enabled);
    const std::size_t total = page.show_all ? parameterCount() : page.available.count();
    const std::size_t pages = total == 0U ? 1U : (total + kListPerPage - 1U) / kListPerPage;
    if (page.list_page >= pages) page.list_page = pages - 1U;

    page.list_boxes.fill(nullptr);
    for (std::size_t slot = 0U; slot < kListPerPage; ++slot) {
        const std::size_t index = page.list_page * kListPerPage + slot;
        if (index >= total) break;
        const ParameterId parameter = page.show_all ? static_cast<ParameterId>(index)
                                                    : page.available.at(index);
        page.list_parameters[slot] = parameter;
        lv_obj_t* box = lv_checkbox_create(page.panel);
        char name[40];
        std::snprintf(name, sizeof(name), "%s  %s", parameterDescriptor(parameter).short_name,
                      page.available.tagOf(parameter));
        lv_checkbox_set_text(box, name);
        darkCheckbox(box);
        lv_obj_set_style_text_font(box, &lv_font_montserrat_16, 0);
        lv_obj_set_pos(box, slot < kListRows ? 16 : 400,
                       8 + static_cast<int>(slot % kListRows) * 38);
        const bool checked = settings.custom_selection
            ? settings.isSelected(parameter)
            : page.available.sourceOf(parameter) != LogSource::Unavailable;
        if (checked) lv_obj_add_state(box, LV_STATE_CHECKED);
        lv_obj_add_event_cb(box, loggingEvent, LV_EVENT_VALUE_CHANGED,
                            reinterpret_cast<void*>(kLogListToggle));
        page.list_boxes[slot] = box;
    }
    char text[24];
    std::snprintf(text, sizeof(text), "%u / %u", static_cast<unsigned>(page.list_page + 1U),
                  static_cast<unsigned>(pages));
    button(page.panel, "<", 0, 284, 64, 56, loggingEvent, kLogListPrevious);
    page.list_page_label = label(page.panel, text, 76, 302, &lv_font_montserrat_16);
    button(page.panel, ">", 150, 284, 64, 56, loggingEvent, kLogListNext);
    button(page.panel, "ALL", 226, 284, 88, 56, loggingEvent, kLogListAll);
    button(page.panel, "NONE", 322, 284, 88, 56, loggingEvent, kLogListNone);
    button(page.panel, "DEFAULT", 418, 284, 112, 56, loggingEvent, kLogListDefault);
    button(page.panel, page.show_all ? "AVAILABLE" : "SHOW ALL", 538, 284, 124, 56,
           loggingEvent, kLogListShowAll);
    button(page.panel, "DONE", 670, 284, 98, 56, loggingEvent, kLogListDone, true);
}

void Ui::scheduleLoggingRender(uint8_t view) {
    if (!logging_page_) return;
    if (logging_page_->pending_render == 0U) lv_async_call(loggingRenderAsync, nullptr);
    logging_page_->pending_render = view;
}

void Ui::loggingRenderAsync(void*) {
    if (!instance_ || !instance_->logging_page_ || !instance_->logger_) return;
    const uint8_t view = instance_->logging_page_->pending_render;
    instance_->logging_page_->pending_render = 0U;
    if (view == 1U) instance_->renderLoggingMain();
    else if (view == 2U) instance_->renderLoggingList();
}

void Ui::loggingEvent(lv_event_t* event) {
    if (!instance_ || !instance_->logger_ || !instance_->logging_page_) return;
    Ui* self = instance_;
    DataLogger& logger = *self->logger_;
    LoggingPage& page = *self->logging_page_;
    const intptr_t action = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    LogSettings settings = logger.settings();
    switch (action) {
        case kLogRecord:
            if (logger.status().recording) logger.requestStop();
            else logger.requestStart();
            return;
        case kLogCombine:
            settings.combine=LogSettings::Combine(lv_dropdown_get_selected(lv_event_get_target(event)));
            logger.setSettings(settings);
            page.edit_second=settings.combine!=LogSettings::Combine::Single;
            self->scheduleLoggingRender(1U);
            return;
        case kLogFirst:
        case kLogSecond:
            page.edit_second=action==kLogSecond;
            self->scheduleLoggingRender(1U);
            return;
        case kLogAuto:
            settings.auto_start = lv_obj_has_state(page.auto_switch, LV_STATE_CHECKED);
            break;
        case kLogTrigger: {
            const uint16_t index = lv_dropdown_get_selected(page.trigger_dropdown);
            if (index >= page.trigger_count) return;
            (page.edit_second?settings.second_trigger:settings.trigger) = page.trigger_options[index];
            logger.setSettings(settings);
            self->scheduleLoggingRender(1U);  // unit and decimals of the threshold change
            return;
        }
        case kLogComparator:
            (page.edit_second?settings.second_comparator:settings.comparator) = lv_dropdown_get_selected(page.comparator_dropdown) == 1U
                                      ? LogComparator::Below : LogComparator::Above;
            break;
        case kLogStopDelay: {
            const uint16_t index = lv_dropdown_get_selected(page.stop_dropdown);
            if (index < LogSettings::kStopDelays.size())
                settings.stop_delay_s = LogSettings::kStopDelays[index];
            break;
        }
        case kLogOpenList:
            page.list_page = 0U;
            self->scheduleLoggingRender(2U);
            return;
        case kLogListPrevious:
            if (page.list_page > 0U) --page.list_page;
            self->scheduleLoggingRender(2U);
            return;
        case kLogListNext:
            ++page.list_page;
            self->scheduleLoggingRender(2U);
            return;
        case kLogListAll:
        case kLogListNone:
            // ALL / NONE act on the list shown (available or all parameters).
            if (!settings.custom_selection) {
                settings.selected.fill(0U);
                for (std::size_t i = 0U; i < page.available.count(); ++i)
                    settings.setSelected(page.available.at(i), true);
            }
            settings.custom_selection = true;
            for (std::size_t i = 0U; i < (page.show_all ? parameterCount() : page.available.count()); ++i)
                settings.setSelected(page.show_all ? static_cast<ParameterId>(i) : page.available.at(i),
                                     action == kLogListAll);
            logger.setSettings(settings);
            self->scheduleLoggingRender(2U);
            return;
        case kLogListDefault:
            settings.custom_selection = false;
            settings.selected.fill(0U);
            logger.setSettings(settings);
            self->scheduleLoggingRender(2U);
            return;
        case kLogListShowAll:
            page.show_all = !page.show_all;
            page.list_page = 0U;
            self->scheduleLoggingRender(2U);
            return;
        case kLogListDone:
            self->scheduleLoggingRender(1U);
            return;
        case kLogListToggle: {
            lv_obj_t* box = lv_event_get_target(event);
            if (!settings.custom_selection) {
                // Start from "all supported" so one click removes one parameter.
                settings.selected.fill(0U);
                for (std::size_t i = 0U; i < page.available.count(); ++i)
                    settings.setSelected(page.available.at(i), true);
                settings.custom_selection = true;
            }
            for (std::size_t slot = 0U; slot < page.list_boxes.size(); ++slot)
                if (page.list_boxes[slot] == box)
                    settings.setSelected(page.list_parameters[slot],
                                         lv_obj_has_state(box, LV_STATE_CHECKED));
            break;
        }
        default:
            return;
    }
    logger.setSettings(settings);
    self->refreshLoggingSettings();
}
