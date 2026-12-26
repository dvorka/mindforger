/*
 mindforger_lib_unit_tests.cpp     MindForger library unit tests

 Copyright (C) 2016-2026 Martin Dvorak <martin.dvorak@mindforger.com>

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include <iostream>
#include <gtest/gtest.h>

#include "../../src/gear/file_utils.h"

#ifdef _WIN32
#include <crtdbg.h>
#include <cstdlib>
#include <windows.h>
#endif

using namespace std;

/*
 * GTest Unit testing.
 *
 * https://github.com/google/googletest/blob/master/googletest/docs/Primer.md
 *
 * Remarks:
 *   - use DISABLED_ prefix before test name to temporarily disable it
 *   - specific test runs:
 *     ./mf_unit                                    has no flag, and thus runs all its tests.
 *     ./mf_unit --gtest_list_tests
 *     ./mf_unit --gtest_filter=CppTestCase.Vector  tun CppTestCase.Vector only
 *     ./mf_unit --gtest_filter=*                   also runs everything, due to the single match-everything * value.
 *     ./mf_unit --gtest_filter=FooTest.*           runs everything in test case FooTest.
 */

/**
 * @brief Verify that MINDFORGER_GIT_HOME environment variable is set.
 *
 * This variable is used to access test data, like MF repositories, stored
 * in Git repository.
 */
char* getMindforgerGitHomePath()
{
    return getenv("M8R_GIT_PATH");
}

/**
 * @brief Verify that repositories used by tests exist.
 *
 * Missing fixtures (wrong M8R_GIT_PATH, incomplete checkout) are reported by their
 * paths before the first test is run - instead of misleading failures of many tests.
 */
static bool checkFixtures()
{
    const string resources{string{getMindforgerGitHomePath()} + "/lib/test/resources/"};
    bool found{true};
    for(const char* fixture:{
        "aa-bm25-repository",
        "aa-repository",
        "amnesia-repository",
        "apiary-repository",
        "autolinking-micro-repository",
        "autolinking-nano-repository",
        "autolinking-repository",
        "basic-repository",
        "benchmark-repository",
        "bugs-repository",
        "markdown-repository",
        "pdfs-library",
        "universe-repository"
    }) {
        if(!m8r::isDirectory((resources + fixture).c_str())) {
            cout << "ERROR: test fixture not found: " << resources << fixture << endl;
            found = false;
        }
    }
    return found;
}

#ifdef _WIN32
/**
 * @brief Report CRT and Windows failures to stderr instead of a modal dialog.
 *
 * a debug build shows a modal dialog on a failed CRT/iterator assertion, on abort()
 * and on a crash. such a dialog blocks the headless CI agent until the whole build
 * times out - w/o the test log, the exit code or any other diagnostics. reporting to
 * stderr instead makes the test run fail fast and say what actually went wrong.
 */
static void reportWindowsFailuresToStderr()
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    // keep the abort() message, but never pop up the Windows Error Reporting dialog
    _set_abort_behavior(_WRITE_ABORT_MSG, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);

    const int reportTypes[] = {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT};
    for(size_t i=0; i<sizeof(reportTypes)/sizeof(reportTypes[0]); i++) {
        _CrtSetReportMode(reportTypes[i], _CRTDBG_MODE_FILE);
        _CrtSetReportFile(reportTypes[i], _CRTDBG_FILE_STDERR);
    }
}
#endif

int main(int argc, char **argv)
{
#ifdef _WIN32
    reportWindowsFailuresToStderr();
#endif

    if(!getMindforgerGitHomePath()) {
        cout << "M8R_GIT_PATH environment variable must be set to run unit tests!" << endl;
        return 1;
    } else if(!checkFixtures()) {
        cout << "Test fixtures are missing - check M8R_GIT_PATH environment variable!"
             << endl;
        return 1;
    } else {
        testing::InitGoogleTest(&argc, argv);
        return RUN_ALL_TESTS();
    }
}
