//----------------------------------------------------------------------------------------------------------------------
// Editor Printout
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <vector>
#include <wx/cmndata.h>
#include <wx/gdicmn.h>
#include <wx/print.h>
#include <wx/stc/stc.h>

// Clients
#include "clients/editorPanel.h"

// Models
#include "models/theme.h"

//----------------------------------------------------------------------------------------------------------------------

// A tab's text on paper, in the theme's colours on white, with the tab's font, tab width and line numbers. Long lines
// wrap. Each page has the tab's name above the text and its number below. The tab must outlive the printout.
class EditorPrintout : public wxPrintout
{
public:
    // The printer's dialog says whether to print only the tab's selection.
    EditorPrintout(EditorPanel& panel, const ThemeModel& theme, const wxPageSetupDialogData& pageSetup,
                   const wxPrinter& printer);
    ~EditorPrintout() override;

    EditorPrintout(const EditorPrintout&) = delete;
    EditorPrintout& operator=(const EditorPrintout&) = delete;
    EditorPrintout(EditorPrintout&&) = delete;
    EditorPrintout& operator=(EditorPrintout&&) = delete;

    void OnPreparePrinting() override;
    void GetPageInfo(int* minPage, int* maxPage, int* pageFrom, int* pageTo) override;
    bool HasPage(int page) override;
    bool OnPrintPage(int page) override;

private:
    const wxPageSetupDialogData& _pageSetup;
    const wxPrinter& _printer;
    wxString _name;

    // Hidden, and sharing the tab's document, so the text and its styling are the tab's but the colours are the
    // printout's.
    wxStyledTextCtrl* _view;

    int _selectionStart;
    int _selectionEnd;

    // Where each page's text starts, and where the last one's ends.
    std::vector<int> _pageStarts;
    int _end = 0;

    // In the printer's logical units, once printing is prepared.
    wxRect _textRect;
    wxRect _headerRect;
    wxRect _footerRect;

    void _layOutPage();
};

//----------------------------------------------------------------------------------------------------------------------
