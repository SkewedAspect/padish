//----------------------------------------------------------------------------------------------------------------------
// Editor Printout
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <utility>
#include <wx/dc.h>
#include <wx/font.h>

// Clients
#include "clients/editorPrintout.h"
#include "clients/editorView.h"
#include "clients/syntax.h"

// Models
#include "models/editorSettings.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// Paper is white, so a theme that leaves out its text colour prints black, not the system's, which in dark mode is
// light.
constexpr RGBColour BLACK{ 0, 0, 0 };
constexpr RGBColour WHITE{ 255, 255, 255 };

// The header and the footer each take a line, with a blank line between them and the text.
constexpr int LINES_ABOVE_AND_BELOW = 4;
}

EditorPrintout::EditorPrintout(EditorPanel& panel, const ThemeModel& theme, const wxPageSetupDialogData& pageSetup,
                               PrintsSelection printsSelection)
    : wxPrintout(panel.getDisplayName()),
      _pageSetup(pageSetup),
      _printsSelection(std::move(printsSelection)),
      _name(panel.getDisplayName())
{
    wxStyledTextCtrl* editor = panel.getEditor();
    _selectionStart = editor->GetSelectionStart();
    _selectionEnd = editor->GetSelectionEnd();

    // Hidden before it's created, so it never shows.
    _view = new wxStyledTextCtrl();
    _view->Hide();
    _view->Create(&panel, wxID_ANY);
    _view->SetDocPointer(editor->GetDocPointer());

    ThemeModel paperTheme = theme;
    if(!paperTheme.text)
    {
        paperTheme.text = BLACK;
    }
    if(!paperTheme.background)
    {
        paperTheme.background = WHITE;
    }

    // The theme copies the default style's font to the others. The tab's zoom isn't part of it.
    const EditorSettingsModel settings = panel.getEditorSettings();
    _view->StyleSetFont(wxSTC_STYLE_DEFAULT, EditorView::buildFont(settings.font));
    SyntaxStyler::applyTheme(_view, panel.getLanguage(), paperTheme);

    // The squiggles are in the document, but the tab puts them only on the text it has shown.
    for(const int indicator : SyntaxStyler::listSquiggleIndicators())
    {
        _view->IndicatorSetStyle(indicator, wxSTC_INDIC_HIDDEN);
    }

    // Scintilla prints only a line number margin, sized for printing itself, so the margin only needs a width.
    _view->SetMarginWidth(EditorView::LINE_NUMBER_MARGIN, settings.showLineNumbers ? 1 : 0);
    _view->SetTabWidth(settings.tabWidth);
    _view->SetPrintColourMode(wxSTC_PRINT_COLOURONWHITE);
    _view->SetPrintWrapMode(wxSTC_WRAP_WORD);
    _view->SetPrintMagnification(0);
}

EditorPrintout::~EditorPrintout()
{
    // Gives up its share of the document, unless it closed with the tab.
    if(_view.get() != nullptr)
    {
        _view->Destroy();
    }
}

void EditorPrintout::OnPreparePrinting()
{
    _pageStarts.clear();
    if(_view.get() == nullptr)
    {
        return;
    }

    const bool printsSelection = _selectionStart < _selectionEnd && _printsSelection();
    int position = printsSelection ? _selectionStart : 0;
    _end = printsSelection ? _selectionEnd : _view->GetLength();

    _layOutPage();
    wxDC* dc = GetDC();
    do
    {
        _pageStarts.push_back(position);
        const int next = _view->FormatRange(false, position, _end, dc, dc, _textRect, GetLogicalPageRect());

        // A page too short for a line takes nothing, and would follow forever.
        if(next <= position)
        {
            break;
        }
        position = next;
    } while(position < _end);
}

void EditorPrintout::GetPageInfo(int* minPage, int* maxPage, int* pageFrom, int* pageTo)
{
    const auto pageCount = static_cast<int>(_pageStarts.size());
    *minPage = 1;
    *maxPage = pageCount;
    *pageFrom = 1;
    *pageTo = pageCount;
}

bool EditorPrintout::HasPage(int page)
{
    return page >= 1 && static_cast<std::size_t>(page) <= _pageStarts.size();
}

bool EditorPrintout::OnPrintPage(int page)
{
    wxDC* dc = GetDC();
    if(dc == nullptr || _view.get() == nullptr || !HasPage(page))
    {
        return false;
    }

    _layOutPage();
    const auto index = static_cast<std::size_t>(page - 1);
    const int start = _pageStarts[index];
    const int end = index + 1 < _pageStarts.size() ? _pageStarts[index + 1] : _end;

    // In the line numbers' colour, a grey, so they're set apart from the text.
    dc->SetFont(_view->StyleGetFont(wxSTC_STYLE_DEFAULT));
    dc->SetTextForeground(_view->StyleGetForeground(wxSTC_STYLE_LINENUMBER));
    dc->DrawLabel(_name, _headerRect);
    dc->DrawLabel(wxString::Format("Page %d of %zu", page, _pageStarts.size()), _footerRect, wxALIGN_CENTRE_HORIZONTAL);

    _view->FormatRange(true, start, end, dc, dc, _textRect, GetLogicalPageRect());
    return true;
}

// Scales the printer's drawing so a screen pixel is the size it is on screen, then fits the header, text and footer
// between the page's margins.
void EditorPrintout::_layOutPage()
{
    MapScreenSizeToPage();
    const wxRect margins = GetLogicalPageMarginsRect(_pageSetup);

    wxDC* dc = GetDC();
    dc->SetFont(_view->StyleGetFont(wxSTC_STYLE_DEFAULT));
    const int lineHeight = dc->GetCharHeight();

    _headerRect = wxRect(margins.x, margins.y, margins.width, lineHeight);
    _footerRect = wxRect(margins.x, margins.GetBottom() + 1 - lineHeight, margins.width, lineHeight);
    _textRect = wxRect(margins.x, margins.y + (2 * lineHeight), margins.width,
                       margins.height - (LINES_ABOVE_AND_BELOW * lineHeight));
}

//----------------------------------------------------------------------------------------------------------------------
