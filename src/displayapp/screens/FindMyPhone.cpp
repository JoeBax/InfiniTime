#include "displayapp/screens/FindMyPhone.h"
#include <lvgl/lvgl.h>

#include "displayapp/DisplayApp.h"
#include "displayapp/InfiniTimeTheme.h"

using namespace Pinetime::Applications::Screens;
using Pinetime::Controllers::ImmediateAlertClient;

namespace {
  constexpr char stopLabelText[] = "Stop";
  constexpr char ringLabelText[] = "Ring";

  void btnImmediateAlertEventHandler(lv_obj_t* obj, lv_event_t event) {
    auto* screen = static_cast<FindMyPhone*>(obj->user_data);
    screen->OnImmediateAlertEvent(obj, event);
  }
}

const FindMyPhone::LabelState FindMyPhone::stoppedLabelState {
  .text = "Alert stopped",
  .color = LV_COLOR_WHITE,
};

const FindMyPhone::LabelState FindMyPhone::noConnectionLabelState {
  .text = "No connection",
  .color = LV_COLOR_WHITE,
};

const FindMyPhone::LabelState FindMyPhone::discoveringLabelState {
  .text = "Checking phone",
  .color = LV_COLOR_WHITE,
};

const FindMyPhone::LabelState FindMyPhone::noServiceLabelState {
  .text = "No service",
  .color = LV_COLOR_WHITE,
};

const FindMyPhone::LabelState FindMyPhone::defaultLabelState {
  .text = "Ready",
  .color = LV_COLOR_WHITE,
};

const FindMyPhone::LabelState FindMyPhone::alertingLabelState {
  .text = "Alerting",
  .color = LV_COLOR_RED,
};

const FindMyPhone::LabelState FindMyPhone::sendFailedLabelState {
  .text = "Communication fail",
  .color = LV_COLOR_WHITE,
};

FindMyPhone::FindMyPhone(Pinetime::Controllers::ImmediateAlertClient& immediateAlertClient) : immediateAlertClient {immediateAlertClient} {
  container = lv_cont_create(lv_scr_act(), nullptr);

  lv_obj_set_size(container, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_local_bg_color(container, LV_CONT_PART_MAIN, LV_STATE_DEFAULT, LV_COLOR_BLACK);
  lv_obj_set_style_local_pad_all(container, LV_CONT_PART_MAIN, LV_STATE_DEFAULT, 0);
  lv_obj_set_style_local_pad_inner(container, LV_CONT_PART_MAIN, LV_STATE_DEFAULT, 0);
  lv_obj_set_style_local_border_width(container, LV_CONT_PART_MAIN, LV_STATE_DEFAULT, 0);

  lblTitle = lv_label_create(lv_scr_act(), nullptr);

  btnStop = lv_btn_create(container, nullptr);
  btnStop->user_data = this;
  lv_obj_set_event_cb(btnStop, btnImmediateAlertEventHandler);
  lv_obj_set_size(btnStop, 114, 76);
  lv_obj_align(btnStop, nullptr, LV_ALIGN_IN_BOTTOM_LEFT, 0, 0);
  lblStop = lv_label_create(btnStop, nullptr);
  lv_label_set_text_static(lblStop, stopLabelText);
  lv_obj_set_style_local_bg_color(btnStop, LV_BTN_PART_MAIN, LV_STATE_DEFAULT, Colors::bgAlt);

  btnRing = lv_btn_create(container, nullptr);
  btnRing->user_data = this;
  lv_obj_set_event_cb(btnRing, btnImmediateAlertEventHandler);
  lv_obj_set_size(btnRing, 114, 76);
  lv_obj_align(btnRing, nullptr, LV_ALIGN_IN_BOTTOM_RIGHT, 0, 0);
  lblRing = lv_label_create(btnRing, nullptr);
  lv_label_set_text_static(lblRing, ringLabelText);
  lv_obj_set_style_local_bg_color(btnRing, LV_BTN_PART_MAIN, LV_STATE_DEFAULT, LV_COLOR_RED);
  refreshTask = lv_task_create(RefreshTaskCallback, LV_DISP_DEF_REFR_PERIOD, LV_TASK_PRIO_MID, this);
  // Refresh ASAP to properly set buttons state.
  Refresh();
}

FindMyPhone::~FindMyPhone() {
  lv_task_del(refreshTask);
  lv_obj_clean(lv_scr_act());
}

void FindMyPhone::OnImmediateAlertEvent(lv_obj_t* obj, lv_event_t event) {
  if (event != LV_EVENT_CLICKED) {
    return;
  }
  ImmediateAlertClient::Levels level;
  if (obj == btnStop) {
    level = ImmediateAlertClient::Levels::NoAlert;
  } else if (obj == btnRing) {
    level = ImmediateAlertClient::Levels::HighAlert;
  } else {
    // Unknown button?
    ASSERT(false);
    return;
  }
  const bool sent = immediateAlertClient.SendImmediateAlert(level);
  lastSendFailed = !sent;
  stopSent = sent && level == ImmediateAlertClient::Levels::NoAlert;
  Refresh();
}

const FindMyPhone::LabelState& FindMyPhone::GetLabelState() const {
  switch (immediateAlertClient.GetState()) {
    case ImmediateAlertClient::State::NoConnection:
      return noConnectionLabelState;
    case ImmediateAlertClient::State::Discovering:
      return discoveringLabelState;
    case ImmediateAlertClient::State::NoIAS:
      return noServiceLabelState;
    case ImmediateAlertClient::State::Connected:
      break;
  }
  if (lastSendFailed) {
    return sendFailedLabelState;
  }
  // The alert state lives in the client, so it survives leaving and reopening the app.
  if (immediateAlertClient.IsAlerting()) {
    return alertingLabelState;
  }
  if (stopSent) {
    return stoppedLabelState;
  }
  return defaultLabelState;
}

void FindMyPhone::Refresh() {
  const auto serviceState = immediateAlertClient.GetState();
  if (!lastServiceState.has_value() || *lastServiceState != serviceState) {
    lastServiceState = serviceState;
    if (serviceState == ImmediateAlertClient::State::Connected) {
      lv_obj_clear_state(btnStop, LV_STATE_DISABLED);
      lv_obj_clear_state(btnRing, LV_STATE_DISABLED);
    } else {
      lv_obj_add_state(btnStop, LV_STATE_DISABLED);
      lv_obj_add_state(btnRing, LV_STATE_DISABLED);
      lastSendFailed = false;
      stopSent = false;
    }
  }

  // Only touch the label when what it should show has changed.
  const LabelState* labelState = &GetLabelState();
  if (labelState != currentLabelState) {
    currentLabelState = labelState;
    lv_obj_set_style_local_text_color(lblTitle, LV_LABEL_PART_MAIN, LV_STATE_DEFAULT, labelState->color);
    lv_label_set_text_static(lblTitle, labelState->text);
    lv_obj_align(lblTitle, nullptr, LV_ALIGN_CENTER, 0, -40);
  }
}
