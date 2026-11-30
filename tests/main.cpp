//----------------------------------------------------------------------------------------------------------------------
// Test Runner
//----------------------------------------------------------------------------------------------------------------------

#define DOCTEST_CONFIG_IMPLEMENT
#include <clocale>
#include <doctest/doctest.h>

//----------------------------------------------------------------------------------------------------------------------

// The standard fixes main's parameter types, and an exception escaping a test run should end it.
// NOLINTNEXTLINE(misc-const-correctness, bugprone-exception-escape)
int main(int argc, char** argv)
{
    // The same character locale PadishApp::OnInit() sets, so file paths convert the way they do in the app.
    std::setlocale(LC_CTYPE, "C.UTF-8");

    return doctest::Context(argc, argv).run();
}

//----------------------------------------------------------------------------------------------------------------------
