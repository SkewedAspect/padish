//----------------------------------------------------------------------------------------------------------------------
// Editor View
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>
#include <vector>
#include <wx/brush.h>
#include <wx/dcclient.h>
#include <wx/pen.h>
#include <wx/sizer.h>

// Clients
#include "clients/editorView.h"
#include "clients/syntax.h"

// Utils
#include "utils/app.h"
#include "utils/font.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// Scintilla 5 has five margins and Scintilla 3.7, in wxWidgets 3.2, three. A margin it doesn't have is 0 wide.
constexpr int MARGIN_COUNT = 5;

// Scintilla keeps each character's style in a byte.
constexpr std::size_t STYLE_COUNT = 256;

// What can change the squiggles on screen: the text or its styling, and scrolling either way.
constexpr auto SQUIGGLE_UPDATES = static_cast<unsigned int>(wxSTC_UPDATE_CONTENT) |
                                  static_cast<unsigned int>(wxSTC_UPDATE_V_SCROLL) |
                                  static_cast<unsigned int>(wxSTC_UPDATE_H_SCROLL);

#ifdef __WXOSX__
struct KeyBinding
{
    int key;
    unsigned int modifiers;
    int command;
};

// What macOS's own text fields do with these keys. wxWidgets' Scintilla starts from the Windows key map and moves only
// some of it to the Mac's keys, so Option+Delete would be Undo. In Scintilla's terms Command is CTRL, Option is ALT and
// Control is META.
constexpr auto COMMAND = static_cast<unsigned int>(wxSTC_KEYMOD_CTRL);
constexpr auto OPTION = static_cast<unsigned int>(wxSTC_KEYMOD_ALT);
constexpr auto CONTROL = static_cast<unsigned int>(wxSTC_KEYMOD_META);
constexpr auto SHIFT = static_cast<unsigned int>(wxSTC_KEYMOD_SHIFT);
constexpr std::array MAC_KEY_BINDINGS = {
    KeyBinding{ wxSTC_KEY_BACK, OPTION, wxSTC_CMD_DELWORDLEFT },
    KeyBinding{ wxSTC_KEY_DELETE, OPTION, wxSTC_CMD_DELWORDRIGHTEND },
    KeyBinding{ wxSTC_KEY_BACK, COMMAND, wxSTC_CMD_DELLINELEFT },
    KeyBinding{ wxSTC_KEY_DELETE, COMMAND, wxSTC_CMD_DELLINERIGHT },

    // The ends of the line as it's wrapped on screen.
    KeyBinding{ wxSTC_KEY_LEFT, COMMAND, wxSTC_CMD_VCHOMEWRAP },
    KeyBinding{ wxSTC_KEY_LEFT, COMMAND | SHIFT, wxSTC_CMD_VCHOMEWRAPEXTEND },
    KeyBinding{ wxSTC_KEY_RIGHT, COMMAND, wxSTC_CMD_LINEENDWRAP },
    KeyBinding{ wxSTC_KEY_RIGHT, COMMAND | SHIFT, wxSTC_CMD_LINEENDWRAPEXTEND },

    KeyBinding{ wxSTC_KEY_UP, OPTION, wxSTC_CMD_PARAUP },
    KeyBinding{ wxSTC_KEY_UP, OPTION | SHIFT, wxSTC_CMD_PARAUPEXTEND },
    KeyBinding{ wxSTC_KEY_DOWN, OPTION, wxSTC_CMD_PARADOWN },
    KeyBinding{ wxSTC_KEY_DOWN, OPTION | SHIFT, wxSTC_CMD_PARADOWNEXTEND },

    // The Emacs keys every macOS text field takes. Its kill buffer (Control+K, then Control+Y) has no Scintilla
    // command, so Control+K only deletes.
    KeyBinding{ 'A', CONTROL, wxSTC_CMD_HOME },
    KeyBinding{ 'A', CONTROL | SHIFT, wxSTC_CMD_HOMEEXTEND },
    KeyBinding{ 'E', CONTROL, wxSTC_CMD_LINEEND },
    KeyBinding{ 'E', CONTROL | SHIFT, wxSTC_CMD_LINEENDEXTEND },
    KeyBinding{ 'B', CONTROL, wxSTC_CMD_CHARLEFT },
    KeyBinding{ 'B', CONTROL | SHIFT, wxSTC_CMD_CHARLEFTEXTEND },
    KeyBinding{ 'F', CONTROL, wxSTC_CMD_CHARRIGHT },
    KeyBinding{ 'F', CONTROL | SHIFT, wxSTC_CMD_CHARRIGHTEXTEND },
    KeyBinding{ 'P', CONTROL, wxSTC_CMD_LINEUP },
    KeyBinding{ 'P', CONTROL | SHIFT, wxSTC_CMD_LINEUPEXTEND },
    KeyBinding{ 'N', CONTROL, wxSTC_CMD_LINEDOWN },
    KeyBinding{ 'N', CONTROL | SHIFT, wxSTC_CMD_LINEDOWNEXTEND },
    KeyBinding{ 'V', CONTROL, wxSTC_CMD_PAGEDOWN },
    KeyBinding{ 'V', CONTROL | SHIFT, wxSTC_CMD_PAGEDOWNEXTEND },
    KeyBinding{ 'D', CONTROL, wxSTC_CMD_CLEAR },
    KeyBinding{ 'H', CONTROL, wxSTC_CMD_DELETEBACK },
    KeyBinding{ 'K', CONTROL, wxSTC_CMD_DELLINERIGHT },
    KeyBinding{ 'L', CONTROL, wxSTC_CMD_VERTICALCENTRECARET },
};

constexpr wxChar FIRST_PRINTABLE_CHARACTER = 0x20;

void assignMacKeys(wxStyledTextCtrl* editor)
{
    for(const KeyBinding& binding : MAC_KEY_BINDINGS)
    {
        editor->CmdKeyAssign(binding.key, static_cast<int>(binding.modifiers), binding.command);
    }

    // A key Scintilla has no command for comes back as a character to type. With Control that's a control character,
    // which doesn't belong in the text; Return and Tab still type. wxWidgets gives a character in Unicode's private
    // use area, such as the Apple logo, as no character at all, which Scintilla would type as NUL, so it's read from
    // AppKit instead.
    editor->Bind(wxEVT_CHAR,
                 [editor](wxKeyEvent& event)
                 {
                     const wxChar character = event.GetUnicodeKey();
                     if(character == WXK_NONE && event.GetKeyCode() == WXK_NONE)
                     {
                         const wxString text = AppUtil::readPrivateUseKeyText();
                         if(!text.empty())
                         {
                             editor->ReplaceSelectionRaw(text.utf8_str());
                         }
                         return;
                     }

                     const bool isControlCharacter = event.RawControlDown() && !event.CmdDown() &&
                                                     character < FIRST_PRINTABLE_CHARACTER && character != L'\r' &&
                                                     character != L'\t';
                     if(!isControlCharacter)
                     {
                         event.Skip();
                     }
                 });
}
#endif
}

//----------------------------------------------------------------------------------------------------------------------

EditorView::EditorView(wxWindow* parent, ThemeModel theme) : wxPanel(parent, wxID_ANY), _theme(std::move(theme))
{
    // wxWidgets gives controls a theme border by default, which GTK draws as a dark frame around the text.
    _editor = new wxStyledTextCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE);

    // Scintilla starts with a 16-pixel margin for markers such as bookmarks, which padish doesn't use.
    _editor->SetMarginWidth(1, 0);

    // Scintilla's default scroll width is 2000 pixels, so the horizontal scrollbar shows even on an empty document.
    // Starting at 1 pixel and tracking the widest line drawn shows it only once a line is wider than the window.
    _editor->SetScrollWidth(1);
    _editor->SetScrollWidthTracking(true);

    // Scintilla styles the text in idle time, about 20 ms at a time, so a large file can be scrolled and edited while
    // it's lexed. With wxSTC_IDLESTYLING_AFTERVISIBLE it styles everything below the visible text in one go, which
    // takes two seconds for a 100 MB Python file.
    _editor->SetIdleStyling(wxSTC_IDLESTYLING_ALL);

#ifdef __WXOSX__
    assignMacKeys(_editor);
#endif

    // Scintilla has no top padding setting, so the panel provides it, painted in the editor's background colour.
    const int padding = FromDIP(6);
    _editor->SetMarginLeft(padding);

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(_editor, wxSizerFlags(1).Expand().Border(wxTOP, padding));
    SetSizer(sizer);

    // The part of the padding above the line number margin is painted in the margin's colour, so the margin runs to
    // the top of the panel.
    Bind(wxEVT_PAINT,
         [this](wxPaintEvent&)
         {
             wxPaintDC dc(this);
             dc.SetPen(*wxTRANSPARENT_PEN);
             dc.SetBrush(wxBrush(_editor->StyleGetBackground(wxSTC_STYLE_LINENUMBER)));
             dc.DrawRectangle(0, 0, _editor->GetMarginWidth(0), _editor->GetPosition().y);
         });

    // The line count changes as the text does, and zoom resizes the digits. Scintilla also reports styling with the
    // text's changes. The window needs both events too.
    _editor->Bind(wxEVT_STC_UPDATEUI,
                  [this](wxStyledTextEvent& event)
                  {
                      _updateLineNumberWidth();
                      if((static_cast<unsigned int>(event.GetUpdated()) & SQUIGGLE_UPDATES) != 0)
                      {
                          _updateSquiggles();
                      }
                      event.Skip();
                  });
    _editor->Bind(wxEVT_STC_ZOOM,
                  [this](wxStyledTextEvent& event)
                  {
                      _updateLineNumberWidth();
                      _updateSquiggles();
                      event.Skip();
                  });

    // A taller window shows more lines without scrolling. Scintilla lays them out after the size event.
    _editor->Bind(wxEVT_SIZE,
                  [this](wxSizeEvent& event)
                  {
                      CallAfter([this] { _updateSquiggles(); });
                      event.Skip();
                  });
}

wxStyledTextCtrl* EditorView::getEditor() const
{
    return _editor;
}

void EditorView::applyLanguage(Language language)
{
    if(language != _language)
    {
        _language = language;
        SyntaxStyler::setLanguage(_editor, language);
        _applyTheme();
    }
}

void EditorView::_applyFont(const wxFont& font)
{
    if(font.GetFaceName() != _editor->StyleGetFaceName(wxSTC_STYLE_DEFAULT) ||
       font.GetPointSize() != _editor->StyleGetSize(wxSTC_STYLE_DEFAULT))
    {
        _editor->StyleSetFont(wxSTC_STYLE_DEFAULT, font);

        // Its StyleClearAll() copies the default style's font to the other styles.
        _applyTheme();
    }
}

const ThemeModel& EditorView::getTheme() const
{
    return _theme;
}

void EditorView::applyTheme(const ThemeModel& theme)
{
    _theme = theme;
    _applyTheme();
}

void EditorView::applyEditorSettings(const EditorSettingsModel& settings)
{
    _applyFont(FontUtil::buildEditorFont(settings.font.face, settings.font.size));

    const int wrapMode = settings.useWordWrap ? wxSTC_WRAP_WORD : wxSTC_WRAP_NONE;
    if(wrapMode != _editor->GetWrapMode())
    {
        _editor->SetWrapMode(wrapMode);
    }
    _setLineNumberWidth(settings.showLineNumbers ? _getLineNumberWidth() : 0);

    if(settings.tabWidth != _editor->GetTabWidth())
    {
        _editor->SetTabWidth(settings.tabWidth);
    }
    if(settings.indentWidth != _editor->GetIndent())
    {
        _editor->SetIndent(settings.indentWidth);
    }
    if(settings.useSpacesForIndent == _editor->GetUseTabs())
    {
        _editor->SetUseTabs(!settings.useSpacesForIndent);
    }
}

void EditorView::_applyTheme()
{
    const Language language = _language.value_or(Language::PLAIN_TEXT);
    SyntaxStyler::applyTheme(_editor, language, _theme);
    _squiggledStyles = SyntaxStyler::listSquiggledStyles(language, _theme);
    _clearSquiggles();
    _updateSquiggles();

    // The panel paints the padding above the editor.
    SetBackgroundColour(_editor->StyleGetBackground(wxSTC_STYLE_DEFAULT));
    Refresh();

    _updateLineNumberWidth();
}

//----------------------------------------------------------------------------------------------------------------------
// Squiggles
//----------------------------------------------------------------------------------------------------------------------

// The text on screen, as far as Scintilla has styled it. Not Colourise(): it would style everything before the visible
// text at once, which is seconds for the end of a large file. Idle styling reaches it soon and sends an update. A long
// line counts only where it's on screen.
std::vector<EditorView::TextRange> EditorView::_findVisibleStyledText() const
{
    std::vector<TextRange> spans;
    const int lineHeight = _editor->TextHeight(0);
    if(lineHeight <= 0)
    {
        return spans;
    }

    const wxSize size = _editor->GetClientSize();
    const int endStyled = _editor->GetEndStyled();
    int textLeft = _editor->GetMarginLeft();
    for(int margin = 0; margin < MARGIN_COUNT; ++margin)
    {
        textLeft += _editor->GetMarginWidth(margin);
    }

    // A character cut off at either edge counts too.
    for(int y = lineHeight / 2; y < size.GetHeight() + lineHeight; y += lineHeight)
    {
        const int start = _editor->PositionBefore(_editor->PositionFromPoint(wxPoint(textLeft, y)));
        const int end =
            std::min(_editor->PositionAfter(_editor->PositionFromPoint(wxPoint(size.GetWidth(), y))), endStyled);
        if(start >= end)
        {
            continue;
        }
        if(!spans.empty() && start <= spans.back().end)
        {
            spans.back().end = std::max(spans.back().end, end);
        }
        else
        {
            spans.push_back(TextRange{ start, end });
        }
    }
    return spans;
}

void EditorView::_updateSquiggles()
{
    std::array<int, STYLE_COUNT> indicators{};
    indicators.fill(-1);
    for(const SyntaxStyler::SquiggledStyle& squiggled : _squiggledStyles)
    {
        indicators.at(static_cast<std::size_t>(squiggled.style)) = squiggled.indicator;
    }

    std::vector<TextRange> spans = _squiggledStyles.empty() ? std::vector<TextRange>{} : _findVisibleStyledText();
    std::vector<SquiggleRun> runs;
    for(const TextRange& span : spans)
    {
        // Each character followed by its style.
        const wxMemoryBuffer styled = _editor->GetStyledText(span.start, span.end);
        const auto* cells = static_cast<const unsigned char*>(styled.GetData());
        const auto length = static_cast<int>(styled.GetDataLen() / 2);
        for(int offset = 0; offset < length; ++offset)
        {
            const int indicator = indicators.at(cells[(offset * 2) + 1]);
            const int position = span.start + offset;
            if(indicator < 0)
            {
                continue;
            }
            if(!runs.empty() && runs.back().indicator == indicator && runs.back().range.end == position)
            {
                runs.back().range.end = position + 1;
            }
            else
            {
                runs.push_back(SquiggleRun{ indicator, TextRange{ position, position + 1 } });
            }
        }
    }
    if(spans == _squiggleSpans && runs == _squiggleRuns)
    {
        return;
    }

    // Squiggles elsewhere stay until their text is on screen again.
    for(const SyntaxStyler::SquiggledStyle& squiggled : _squiggledStyles)
    {
        _editor->SetIndicatorCurrent(squiggled.indicator);
        for(const TextRange& span : spans)
        {
            _editor->IndicatorClearRange(span.start, span.end - span.start);
        }
    }
    for(const SquiggleRun& run : runs)
    {
        _editor->SetIndicatorCurrent(run.indicator);
        _editor->IndicatorFillRange(run.range.start, run.range.end - run.range.start);
    }
    _squiggleSpans = std::move(spans);
    _squiggleRuns = std::move(runs);
}

// A new theme or language may squiggle other roles, or none.
void EditorView::_clearSquiggles()
{
    for(const int indicator : SyntaxStyler::listSquiggleIndicators())
    {
        _editor->SetIndicatorCurrent(indicator);
        _editor->IndicatorClearRange(0, _editor->GetLength());
    }
    _squiggleSpans.clear();
    _squiggleRuns.clear();
}

//----------------------------------------------------------------------------------------------------------------------
// Line numbers
//----------------------------------------------------------------------------------------------------------------------

// Room for the last line's number, and at least three digits so the margin doesn't grow while a short file is typed.
int EditorView::_getLineNumberWidth() const
{
    const int lineCount = std::max(_editor->GetLineCount(), 999);
    return _editor->TextWidth(wxSTC_STYLE_LINENUMBER, wxString::Format("_%d", lineCount));
}

void EditorView::_updateLineNumberWidth()
{
    if(_editor->GetMarginWidth(0) > 0)
    {
        _setLineNumberWidth(_getLineNumberWidth());
    }
}

void EditorView::_setLineNumberWidth(int width)
{
    if(width == _editor->GetMarginWidth(0))
    {
        return;
    }
    _editor->SetMarginWidth(0, width);

    // The padding above the editor carries on the margin's colour.
    RefreshRect(wxRect(0, 0, GetClientSize().GetWidth(), _editor->GetPosition().y));
}

//----------------------------------------------------------------------------------------------------------------------
