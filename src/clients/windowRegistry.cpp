//----------------------------------------------------------------------------------------------------------------------
// Window Registry
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <wx/app.h>
#include <wx/weakref.h>

// Clients
#include "clients/editorFrame.h"
#include "clients/windowRegistry.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// The windows that have been active, the most recent last: wxTopLevelWindows keeps the order they were made in. Gone
// windows leave empty references, which go at the next activation.
std::vector<wxWeakRef<EditorFrame>> activationOrder;

bool isOpen(EditorFrame* frame)
{
    return frame != nullptr && !wxTheApp->IsScheduledForDestruction(frame);
}
}

//----------------------------------------------------------------------------------------------------------------------

void WindowRegistry::noteActivated(EditorFrame& frame)
{
    const auto isThisOrGone = [&frame](const wxWeakRef<EditorFrame>& entry)
    {
        return entry.get() == nullptr || entry.get() == &frame;
    };
    activationOrder.erase(std::remove_if(activationOrder.begin(), activationOrder.end(), isThisOrGone),
                          activationOrder.end());
    activationOrder.emplace_back(&frame);
}

std::vector<EditorFrame*> WindowRegistry::listFrames()
{
    std::vector<EditorFrame*> frames;
    for(wxWindow* window : wxTopLevelWindows)
    {
        auto* frame = dynamic_cast<EditorFrame*>(window);
        if(isOpen(frame))
        {
            frames.push_back(frame);
        }
    }
    return frames;
}

std::vector<EditorFrame*> WindowRegistry::listFramesByActivation()
{
    std::vector<EditorFrame*> frames;
    for(auto entry = activationOrder.rbegin(); entry != activationOrder.rend(); ++entry)
    {
        if(isOpen(entry->get()))
        {
            frames.push_back(entry->get());
        }
    }
    for(EditorFrame* frame : listFrames())
    {
        if(std::find(frames.begin(), frames.end(), frame) == frames.end())
        {
            frames.push_back(frame);
        }
    }
    return frames;
}

EditorFrame* WindowRegistry::findFrontFrame()
{
    EditorFrame* owner = findOwner(findActiveWindow());
    if(isOpen(owner))
    {
        return owner;
    }
    const std::vector<EditorFrame*> frames = listFramesByActivation();
    return frames.empty() ? nullptr : frames.front();
}

EditorFrame* WindowRegistry::findFrameAt(const wxPoint& point, EditorFrame* preferred)
{
    const auto isAt = [&point](const EditorFrame* frame)
    {
        return frame->IsShown() && !frame->IsIconized() && frame->GetScreenRect().Contains(point);
    };
    if(preferred != nullptr && isAt(preferred))
    {
        return preferred;
    }
    for(EditorFrame* frame : listFramesByActivation())
    {
        if(isAt(frame))
        {
            return frame;
        }
    }
    return nullptr;
}

wxTopLevelWindow* WindowRegistry::findActiveWindow()
{
    for(wxWindow* window : wxTopLevelWindows)
    {
        auto* topLevel = dynamic_cast<wxTopLevelWindow*>(window);
        if(topLevel != nullptr && topLevel->IsActive())
        {
            return topLevel;
        }
    }
    return nullptr;
}

EditorFrame* WindowRegistry::findOwner(wxWindow* window)
{
    if(window == nullptr)
    {
        return nullptr;
    }
    auto* frame = dynamic_cast<EditorFrame*>(window);
    if(frame != nullptr)
    {
        return frame;
    }
    wxWindow* parent = window->GetParent();
    return parent != nullptr ? dynamic_cast<EditorFrame*>(wxGetTopLevelParent(parent)) : nullptr;
}

//----------------------------------------------------------------------------------------------------------------------
