# mindforger-gui-tests.pro     Qt project file for GUI tests
#
# Copyright (C) 2016-2026 Martin Dvorak <martin.dvorak@mindforger.com>
#
# This program is free software; you can redistribute it and/or
# modify it under the terms of the GNU General Public License
# as published by the Free Software Foundation; either version 2
# of the License, or (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program. If not, see <http://www.gnu.org/licenses/>.

TARGET = mindforger
# GUI tests are linked w/ objects of the application, which must be built first - see
# cd build && make test-app
#
# Linux only: other platforms have objects elsewhere

TEMPLATE = app
TARGET = mindforger-gui-tests

QT += widgets testlib webengine webenginewidgets
CONFIG += c++14 console
DEFINES += MF_QT_WEB_ENGINE MF_MD_2_HTML_CMARK

APP = $$PWD/../..
DEPS = $$PWD/../../../deps
INCLUDEPATH += $$PWD/../../../lib/src $$APP $$APP/src/qt

APP_OBJECTS = $$files($$APP/*.o)
# main()
APP_OBJECTS -= $$APP/mindforger.o
OBJECTS += $$APP_OBJECTS
PRE_TARGETDEPS += $$APP/../lib/libmindforger.a

LIBS += -L$$APP/../lib -lmindforger -lcurl -lhunspell -lz
LIBS += -L$$DEPS/cmark-gfm/build/extensions -lcmark-gfm-extensions
LIBS += -L$$DEPS/cmark-gfm/build/src -lcmark-gfm

SOURCES += gui_test.cpp
