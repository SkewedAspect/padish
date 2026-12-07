//----------------------------------------------------------------------------------------------------------------------
// Test Runner
//----------------------------------------------------------------------------------------------------------------------

#define DOCTEST_CONFIG_IMPLEMENT
#include <clocale>
#include <doctest/doctest.h>
#include <wx/log.h>

//----------------------------------------------------------------------------------------------------------------------

// The standard fixes main's parameter types, and an exception escaping a test run should end it.
// NOLINTNEXTLINE(misc-const-correctness, bugprone-exception-escape)
int main(int argc, char** argv)
{
    // The same character locale PadishApp::OnInit() sets, so file paths convert the way they do in the app.
    std::setlocale(LC_CTYPE, "C.UTF-8");

    // As PadishApp::OnInit() does, so a failure a test causes on purpose isn't logged.
    wxLog::EnableLogging(false);

    return doctest::Context(argc, argv).run();
}

//----------------------------------------------------------------------------------------------------------------------
