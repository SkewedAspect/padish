//----------------------------------------------------------------------------------------------------------------------
// Window Registry
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <vector>
#include <wx/gdicmn.h>
#include <wx/toplevel.h>

//----------------------------------------------------------------------------------------------------------------------

class EditorFrame;

// padish's editor windows. A window that has closed stays in wxTopLevelWindows until the next idle event, and none of
// these count it. A question about unsaved changes runs an event loop, which can delete windows, so a list is never
// kept across one: it's asked for again.
namespace WindowRegistry
{
// Called as a window comes to the front.
void noteActivated(EditorFrame& frame);

// In the order they were made.
std::vector<EditorFrame*> listFrames();

// The most recently active first. Windows never active yet come last, in the order they were made.
std::vector<EditorFrame*> listFramesByActivation();

// The window the user is working in: the active one, or the one whose own window, such as its find dialog, is active.
// When neither, as under macOS's About panel or with padish in the background, the one active most recently.
EditorFrame* findFrontFrame();

// The window at a point on the screen. A point the preferred window covers is in it; otherwise the window active most
// recently wins where they overlap, since wxFindWindowAtPoint() goes by the order they were made in on macOS and GTK.
EditorFrame* findFrameAt(const wxPoint& point, EditorFrame* preferred);

// Null when no wxWidgets window is active: padish is in the background, or a window wxWidgets didn't make, such as
// macOS's About panel, is in front.
wxTopLevelWindow* findActiveWindow();

// The editor window a top-level window belongs to: the window itself, or the one it was opened over, as a find dialog
// or a print preview is. Null for any other window, such as Settings.
EditorFrame* findOwner(wxWindow* window);
}

//----------------------------------------------------------------------------------------------------------------------
