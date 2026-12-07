//----------------------------------------------------------------------------------------------------------------------
// Font Utilities
//----------------------------------------------------------------------------------------------------------------------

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
// Hack first, then the system's own fixed-width fonts, each with bold and italic faces. wxWidgets' fixed-width system
// font is only right on macOS: GTK gives the proportional GUI font for it, and Windows its old bitmap font. On Linux,
// Monospace is fontconfig's name for the system's choice. Windows XP has no Consolas.
#ifdef __WXOSX__
constexpr std::array DEFAULT_FACES = { "Hack", "Menlo" };
#elif defined(__WXMSW__)
constexpr std::array DEFAULT_FACES = { "Hack", "Consolas", "Courier New" };
#else
constexpr std::array DEFAULT_FACES = { "Hack", "Monospace" };
#endif

// Empty when none of them is installed. Looked up once, since wxWidgets lists the installed fonts once too.
const wxString& getDefaultFace()
{
    static const wxString DEFAULT_FACE = []
    {
        for(const char* face : DEFAULT_FACES)
        {
            if(wxFontEnumerator::IsValidFacename(face))
            {
                return wxString(face);
            }
        }
        return wxString();
    }();
    return DEFAULT_FACE;
}
}

//----------------------------------------------------------------------------------------------------------------------

wxFont FontUtil::buildEditorFont(const wxString& faceName, int size)
{
    // Given a face that isn't installed, such as one chosen on another computer, SetFaceName() empties the font, and
    // wxWidgets fills it in with the proportional GUI font.
    const bool isInstalled = !faceName.empty() && wxFontEnumerator::IsValidFacename(faceName);
    const wxString& face = isInstalled ? faceName : getDefaultFace();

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
