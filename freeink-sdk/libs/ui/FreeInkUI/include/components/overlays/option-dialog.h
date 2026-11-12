#pragma once

#include <algorithm>

#include "../../FreeInkUICore.h"
#include "../controls/button.h"
#include "../text-selection.h"

namespace freeink {
namespace ui {

struct DialogOption {
  const char* label = nullptr;
  ActionId action = NO_ACTION;
  int16_t value = 0;
  State state = StateNormal;
  bool enabled = true;
  // Horizontal rows only: fixed slot width (e.g. a square "+" button); 0
  // shares the remaining width equally with the other flexible options.
  int16_t width = 0;
};

struct OptionDialogProps {
  // Three optional text slots, top to bottom: a small caption ("Skip this
  // event?"), a prominent multi-line headline (an event or book title), and a
  // body line (a time range, a detail). Each renders with its own style and
  // honors that style's alignment and maxLines.
  const char* title = nullptr;
  const char* headline = nullptr;
  const char* message = nullptr;
  const DialogOption* options = nullptr;
  uint8_t optionCount = 0;
  // Reserved band between the text slots and the buttons for caller-drawn
  // content (a slider, a preview). optionDialog() returns its rect.
  int16_t contentHeight = 0;
  TextStyle titleText{};
  TextStyle headlineText{};
  TextStyle messageText{};
  TextStyle buttonText{};
  StyleSet styles{};        // dialog panel
  StyleSet buttonStyles{};  // option buttons
  Insets padding{12, 16, 12, 16};
  int16_t buttonHeight = 44;
  int16_t gap = 8;
  uint16_t inputMask = InputDefault | InputPrev | InputNext;
  // Stack options vertically (one per row) instead of in one bottom row;
  // better for narrow portrait panels or more than three options.
  bool verticalOptions = false;
  // Plain options with a leading dash instead of a filled selection.
  bool selectionMarker = false;
  // Vertical option grids; zero keeps the original single-column layout.
  uint8_t columns = 0;
  // Vertical options only: show visibleOptions of them, starting at
  // firstOption, with a scroll bar beside them; 0 shows all. The caller moves
  // firstOption to keep the selected option in view. Only the shown options
  // are registered, so InputPrev/InputNext focus stops at the window's edge;
  // a scrolling dialog needs the caller to own button navigation.
  uint8_t firstOption = 0;
  uint8_t visibleOptions = 0;
  // Dim everything behind the dialog with a dither so stale chrome reads as
  // inactive on e-paper.
  bool dimBackground = false;
};

// How many options optionDialog draws, and the first one, for a vertical
// window; every option otherwise.
inline uint8_t optionDialogShownCount(const OptionDialogProps& props) {
  if (!props.verticalOptions || props.visibleOptions == 0 || props.visibleOptions >= props.optionCount) {
    return props.optionCount;
  }
  return props.visibleOptions;
}

inline uint8_t optionDialogFirstShown(const OptionDialogProps& props) {
  const uint8_t last = static_cast<uint8_t>(props.optionCount - optionDialogShownCount(props));
  return props.firstOption < last ? props.firstOption : last;
}

// Stacked options with the em dash read like a list; the text slots start at
// the labels, after the reserved dash gutter.
inline int16_t optionDialogTextInset(const OptionDialogProps& props) {
  return props.selectionMarker && props.verticalOptions ? EM_DASH_ADVANCE : 0;
}

// One-line-tall rect at y for a wrapped text slot, narrowed to balance the
// lines and kept on the slot's alignment edge (or center).
inline Rect balancedTextRect(const DrawTarget& target, const Rect area, const int16_t y, const char* text,
                             const TextStyle& style) {
  const int16_t width = balancedWrapWidth(target, text, style, area.width);
  int16_t x = area.x;
  if (style.align == TextAlign::Center)
    x = static_cast<int16_t>(x + (area.width - width) / 2);
  else if (style.align == TextAlign::Right)
    x = static_cast<int16_t>(x + area.width - width);
  return Rect{x, y, width, 1};
}

// Panel height optionDialog needs at the given width — thin sugar over
// measureWrappedText so callers size the dialog instead of guessing:
//
//   const int16_t h = optionDialogHeight(ui.target(), props, 340);
//   optionDialog(ui, centeredRect(ui.safeRect(), {340, h}), props);
inline int16_t optionDialogHeight(const DrawTarget& target, const OptionDialogProps& props, const int16_t width) {
  const int16_t contentW =
      static_cast<int16_t>(width - props.padding.left - props.padding.right - optionDialogTextInset(props));
  int16_t height = static_cast<int16_t>(props.padding.top + props.padding.bottom);
  if (props.title) {
    // Honors titleText.maxLines (default 1), so long captions can opt in to
    // wrapping and the panel grows to match.
    height = static_cast<int16_t>(height + measureWrappedText(target, props.title, props.titleText, contentW).height +
                                  props.gap);
  }
  if (props.headline) {
    height = static_cast<int16_t>(
        height + measureWrappedText(target, props.headline, props.headlineText, contentW).height + props.gap);
  }
  if (props.message) {
    height =
        static_cast<int16_t>(height + measureWrappedText(target, props.message, props.messageText, contentW).height);
  }
  if (props.contentHeight > 0) {
    height = static_cast<int16_t>(height + props.gap + props.contentHeight);
  }
  if (props.options && props.optionCount > 0) {
    const uint8_t shown = optionDialogShownCount(props);
    const int16_t buttonsH = props.verticalOptions
                                 ? static_cast<int16_t>(((shown + (props.columns ? props.columns : 1) - 1) /
                                                         (props.columns ? props.columns : 1)) *
                                                            (props.buttonHeight + props.gap) -
                                                        props.gap)
                                 : props.buttonHeight;
    height = static_cast<int16_t>(height + props.gap + buttonsH);
  }
  return height;
}

// Returns the reserved content band (empty when contentHeight is 0) so the
// caller can draw its own control into the dialog.
template <size_t MaxInteractions>
Rect optionDialog(Frame<MaxInteractions>& frame, Rect rect, const OptionDialogProps& props) {
  if (props.dimBackground) {
    frame.target().fill(frame.screen(), Paint::dither(Color::LightGray));
  }
  StyleSet styles = props.styles.unset() ? defaultPopupStyles() : props.styles;
  const BoxStyle& style = styles.resolve(StateNormal);
  frame.target().fill(rect, style.background, style.radius, style.corners);
  if (style.border.kind != PaintKind::None && style.borderWidth > 0) {
    frame.target().stroke(rect, style.border, style.borderWidth, style.radius, style.corners);
  }

  Rect content = rect.inset(props.padding);
  const int16_t textInset = optionDialogTextInset(props);
  const Rect textArea{static_cast<int16_t>(content.x + textInset), content.y,
                      static_cast<int16_t>(content.width - textInset), content.height};
  int16_t cursorY = content.y;
  if (props.title) {
    // Same one-pass wrap-and-draw as the headline below, so the height
    // reserved by optionDialogHeight always matches the rendered lines.
    const int16_t lh = frame.target().lineHeight(props.titleText.font);
    TextStyle lineStyle = props.titleText;
    lineStyle.align = TextAlign::Left;  // runs arrive already positioned
    lineStyle.maxLines = 1;
    int16_t lines = 0;
    layoutText(frame.target(), balancedTextRect(frame.target(), textArea, cursorY, props.title, props.titleText),
               props.title, props.titleText, [&](const char* line, Rect r) {
                 frame.target().text(r, line, lineStyle);
                 ++lines;
               });
    cursorY = static_cast<int16_t>(cursorY + lines * lh + props.gap);
  }

  if (props.headline) {
    // Wrap and draw in one layoutText pass so the reserved height always
    // matches the rendered lines; the height-1 rect top-anchors the block at
    // the cursor (vertical centering only engages when the rect is taller
    // than the text).
    const int16_t lh = frame.target().lineHeight(props.headlineText.font);
    TextStyle lineStyle = props.headlineText;
    lineStyle.align = TextAlign::Left;  // runs arrive already positioned
    lineStyle.maxLines = 1;
    int16_t lines = 0;
    layoutText(frame.target(), balancedTextRect(frame.target(), textArea, cursorY, props.headline, props.headlineText),
               props.headline, props.headlineText, [&](const char* line, Rect r) {
                 frame.target().text(r, line, lineStyle);
                 ++lines;
               });
    cursorY = static_cast<int16_t>(cursorY + lines * lh + props.gap);
  }

  const uint8_t shown = optionDialogShownCount(props);
  const uint8_t first = optionDialogFirstShown(props);
  int16_t buttonsH = 0;
  if (props.options && props.optionCount > 0) {
    buttonsH = props.verticalOptions ? static_cast<int16_t>(((shown + (props.columns ? props.columns : 1) - 1) /
                                                             (props.columns ? props.columns : 1)) *
                                                                (props.buttonHeight + props.gap) -
                                                            props.gap)
                                     : props.buttonHeight;
  }

  // Caller-drawn content band, directly above the buttons.
  Rect contentBand{};
  int16_t slotsBottom = static_cast<int16_t>(content.bottom() - buttonsH - (buttonsH ? props.gap : 0));
  if (props.contentHeight > 0) {
    contentBand =
        Rect{content.x, static_cast<int16_t>(slotsBottom - props.contentHeight), content.width, props.contentHeight};
    slotsBottom = static_cast<int16_t>(contentBand.y - props.gap);
  }

  if (props.message) {
    Rect messageRect = balancedTextRect(frame.target(), textArea, cursorY, props.message, props.messageText);
    messageRect.height = static_cast<int16_t>(slotsBottom - cursorY);
    drawText(frame.target(), messageRect, props.message, props.messageText);
  }

  if (!props.options || props.optionCount == 0) return contentBand;
  Rect buttons{content.x, static_cast<int16_t>(content.bottom() - buttonsH), content.width, buttonsH};
  if (shown < props.optionCount) {
    // Scroll bar right of the options: a hairline track and a solid thumb
    // sized to the shown share (solid ink only, like list scroll bars).
    constexpr int16_t BAR_W = 4;
    buttons.width = static_cast<int16_t>(buttons.width - BAR_W - props.gap);
    const Rect track{static_cast<int16_t>(buttons.right() + props.gap), buttons.y, BAR_W, buttons.height};
    frame.target().fill(Rect{static_cast<int16_t>(track.x + BAR_W / 2 - 1), track.y, 1, track.height},
                        Paint::solid(Color::Black));
    // At least BAR_W tall so a long list still shows a thumb.
    int16_t thumbH = static_cast<int16_t>(track.height * shown / props.optionCount);
    if (thumbH < BAR_W) thumbH = BAR_W;
    int16_t thumbY = static_cast<int16_t>(track.y + track.height * first / props.optionCount);
    if (thumbY + thumbH > track.bottom()) thumbY = static_cast<int16_t>(track.bottom() - thumbH);
    frame.target().fill(Rect{track.x, thumbY, BAR_W, thumbH}, Paint::solid(Color::Black));
  }
  // Horizontal rows: fixed-width options keep their width, the rest split the
  // remainder equally.
  int32_t fixedW = 0;
  uint8_t flexCount = 0;
  for (uint8_t i = 0; i < props.optionCount; ++i) {
    if (props.options[i].width > 0)
      fixedW += props.options[i].width;
    else
      ++flexCount;
  }
  const int32_t flexTotal = buttons.width - (props.optionCount - 1) * props.gap - fixedW;
  const int16_t flexW = flexCount > 0 && flexTotal > 0 ? static_cast<int16_t>(flexTotal / flexCount) : 0;
  int16_t optionX = buttons.x;
  for (uint8_t i = first; i < first + shown; ++i) {
    const DialogOption& option = props.options[i];
    Rect optionRect;
    if (props.verticalOptions) {
      const int columns = props.columns ? props.columns : 1;
      const int column = (i - first) % columns;
      const int row = (i - first) / columns;
      const int width = (buttons.width - (columns - 1) * props.gap) / columns;
      optionRect = Rect{static_cast<int16_t>(buttons.x + column * (width + props.gap)),
                        static_cast<int16_t>(buttons.y + row * (props.buttonHeight + props.gap)),
                        static_cast<int16_t>(width), props.buttonHeight};
    } else {
      const int16_t w = option.width > 0 ? option.width : flexW;
      optionRect = Rect{optionX, buttons.y, w, buttons.height};
      optionX = static_cast<int16_t>(optionX + w + props.gap);
    }
    ButtonProps bp;
    bp.label = option.label;
    bp.action = option.action;
    bp.value = option.value;
    bp.inputMask = props.inputMask;
    bp.state = option.state;
    bp.text = props.buttonText;
    bp.styles = props.buttonStyles;
    // Selection marks follow docs/brand-manual.md: focus is the em dash,
    // the active choice is a bold, underlined label. They are independent.
    const bool activeChoice = hasState(option.state, StateSelected) || hasState(option.state, StateActive) ||
                              hasState(option.state, StateChecked);
    const bool listStyle = props.selectionMarker && props.verticalOptions;
    if (props.selectionMarker) {
      bp.styles = StyleSet{};
      bp.styles.explicitlySet = true;
      if (listStyle) {
        // Stacked options read like a list: left-aligned labels after the
        // reserved dash gutter, so focus never moves the text.
        bp.padding.left = EM_DASH_ADVANCE;
        bp.text.align = TextAlign::Left;
        bp.text.bold = bp.text.bold || activeChoice;
      } else if (optionRect.width >= EM_DASH_WIDTH + 60) {
        // Reserve the marker only when the option has room; compact steppers
        // retain their full text area.
        bp.padding.left = static_cast<int16_t>(EM_DASH_WIDTH + 10);
      }
    }
    bp.minTouchSize = frame.device().minTouchSize;
    bp.enabled = option.enabled;
    // Buttons always center their label; stacked options draw it themselves.
    if (listStyle) bp.label = nullptr;
    button(frame, optionRect, bp);
    if (listStyle && option.label) {
      frame.target().text(optionRect.inset(bp.padding), option.label, bp.text);
    }
    if (!props.selectionMarker || !option.enabled) continue;
    const State state = frame.stateFor(option.action, option.value, option.state);
    if (hasState(state, StateDisabled)) continue;
    const int textX = optionRect.x + bp.padding.left;
    const int textW = std::max<int>(0, optionRect.width - bp.padding.left - bp.padding.right);
    if (listStyle && activeChoice) {
      drawTextUnderline(frame.target(),
                        Rect{static_cast<int16_t>(textX), optionRect.y, static_cast<int16_t>(textW), optionRect.height},
                        option.label, bp.text);
    }
    if (hasState(state, StateFocused) || (!listStyle && activeChoice)) {
      int labelX = textX;
      if (!listStyle) {
        const int labelWidth = std::min<int>(
            frame.target().measureText(bp.text.font, option.label ? option.label : "", bp.text).width, textW);
        labelX += (textW - labelWidth) / 2;
      }
      drawEmDashBefore(frame.target(), labelX, optionRect.y + optionRect.height / 2);
    }
  }
  return contentBand;
}

}  // namespace ui
}  // namespace freeink
