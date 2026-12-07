//----------------------------------------------------------------------------------------------------------------------
// Font Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <wx/dir.h>
#include <wx/filename.h>
#include <wx/fontenum.h>
#include <wx/settings.h>
#include <wx/stdpaths.h>

// Utils
#include "utils/font.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// The system's own fixed-width fonts, each with bold and italic faces. wxWidgets' fixed-width system font is only
// right on macOS: GTK gives the proportional GUI font for it, and Windows its old bitmap font. On Linux, Monospace is
// fontconfig's name for the system's choice. Windows XP has no Consolas.
#ifdef __WXOSX__
constexpr std::array SYSTEM_FACES = { "Menlo" };
#elif defined(__WXMSW__)
constexpr std::array SYSTEM_FACES = { "Consolas", "Courier New" };
#else
constexpr std::array SYSTEM_FACES = { "Monospace" };
#endif

// Empty when none of them is installed. Looked up once, since wxWidgets lists the installed fonts once too.
const wxString& getSystemFace()
{
    static const wxString SYSTEM_FACE = []
    {
        for(const char* face : SYSTEM_FACES)
        {
            if(wxFontEnumerator::IsValidFacename(face))
            {
                return wxString(face);
            }
        }
        return wxString();
    }();
    return SYSTEM_FACE;
}
}

//----------------------------------------------------------------------------------------------------------------------

wxFont FontUtil::buildFixedWidthFont(std::initializer_list<wxString> faces, int size)
{
    // Given a face that isn't installed, such as one chosen on another computer, SetFaceName() empties the font, and
    // wxWidgets fills it in with the proportional GUI font.
    const auto* installed = std::find_if(faces.begin(), faces.end(), [](const wxString& face)
                                         { return !face.empty() && wxFontEnumerator::IsValidFacename(face); });
    const wxString& face = installed != faces.end() ? *installed : getSystemFace();

    wxFont font = wxSystemSettings::GetFont(wxSYS_ANSI_FIXED_FONT);
    if(!face.empty())
    {
        font.SetFaceName(face);
    }
    font.SetPointSize(size);
    return font;
}

void FontUtil::addBundledFonts()
{
#if wxUSE_PRIVATE_FONTS && !defined(__WXOSX__)
    const wxString folder = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath() + "/fonts";
    wxArrayString paths;
    if(wxDir::Exists(folder))
    {
        wxDir::GetAllFiles(folder, &paths, "*.ttf", wxDIR_FILES);
    }
    for(const wxString& path : paths)
    {
        wxFont::AddPrivateFont(path);
    }
#endif
}

//----------------------------------------------------------------------------------------------------------------------
