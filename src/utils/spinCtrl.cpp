//----------------------------------------------------------------------------------------------------------------------
// Spin Control Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>

// Utils
#include "utils/spinCtrl.h"

//----------------------------------------------------------------------------------------------------------------------

// On macOS, wxSpinCtrl is wxWidgets' generic implementation, a text control plus a spin button, and its wxEVT_CHAR
// handler steps the value on Up and Down when the control has wxSP_ARROW_KEYS. A macOS text field sends wxEVT_KEY_DOWN
// for those keys but no wxEVT_CHAR, so they never reach that handler and the text field moves its caret instead. This
// is https://github.com/wxWidgets/wxWidgets/issues/17342, unfixed in 3.3.4.
//
// The workaround steps the value in a char hook handler on the spin control. Unlike a key-down event, a char hook event
// goes up through the focused window's parents, so the handler sees keys typed in the control's text part, which
// wxWidgets' public API doesn't expose.
void SpinCtrlUtil::bindArrowKeys(wxSpinCtrl* control)
{
    control->Bind(wxEVT_CHAR_HOOK,
                  [control](wxKeyEvent& event)
                  {
                      const int key = event.GetKeyCode();
                      // The handler doesn't call Skip() for Up and Down: a handled char hook event stops
                      // wxEVT_KEY_DOWN and wxEVT_CHAR from being generated, so on a wxWidgets release that fixes the
                      // bug, each press still steps the value once.
                      if(key != WXK_UP && key != WXK_DOWN)
                      {
                          event.Skip();
                          return;
                      }

                      // The control's value catches up with typed text only when it loses focus, so the step starts
                      // from the typed text, as the spin buttons do.
                      const int min = control->GetMin();
                      const int max = control->GetMax();
                      long typed = 0;
                      const int current = control->GetTextValue().ToLong(&typed)
                                              ? static_cast<int>(std::clamp<long>(typed, min, max))
                                              : control->GetValue();
                      const int step = key == WXK_UP ? 1 : -1;
                      control->SetValue(std::clamp(current + step, min, max));

                      // SetValue() sends no event.
                      wxSpinEvent spinEvent(wxEVT_SPINCTRL, control->GetId());
                      spinEvent.SetEventObject(control);
                      spinEvent.SetPosition(control->GetValue());
                      control->ProcessWindowEvent(spinEvent);
                  });
}

//----------------------------------------------------------------------------------------------------------------------
