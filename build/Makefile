# Copyright (C) 2016-2026 Martin Dvorak <martin.dvorak@mindforger.com>
#
# MindForger thinking notebook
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
#

.DEFAULT_GOAL := help

#
# variables
#

# lib/src/app_info.h (MINDFORGER_VERSION_STRING) is the authoritative version source
MINDFORGER_VERSION := $(shell sed -n 's/.*MINDFORGER_VERSION_STRING "\(.*\)"/\1/p' ../lib/src/app_info.h)
MINDFORGER_VERSION_MAJOR_MINOR := $(word 1,$(subst ., ,$(MINDFORGER_VERSION))).$(word 2,$(subst ., ,$(MINDFORGER_VERSION)))
MINDFORGER_PREVIOUS_MINOR_VERSION := $(shell echo $(MINDFORGER_VERSION) | awk -F. '{minor=$$2-1; if (minor<0) minor=0; print $$1"."minor".0"}')
MINDFORGER_RELEASE_BASE_DIR := $(HOME)/p/mindforger/release
MINDFORGER_RELEASE_DIR := $(MINDFORGER_RELEASE_BASE_DIR)/$(MINDFORGER_VERSION)-maker

MF_MAKER_WORKING_DIR := $(MINDFORGER_RELEASE_BASE_DIR)/maker-at-work

# class name like My_Class_Name used by C++ class generators
CLASS_NAME := "New_Class"
# l10n language: cs, en, es, hi, zh_cn
MF_LANG := "en"
# Debian release codename: bookworm trixie (see debian/debian-releases.conf)
DEBIAN_RELEASE :=
# Fedora release number: 43 44 (see fedora/fedora-releases.conf)
FEDORA_RELEASE :=
# MindForger version to be added/updated/removed in Debian PPA
MF_VERSION := $(MINDFORGER_VERSION)
# CPU cores thant can be used to build the project
ifeq ($(shell hostname), skunkworks)
  CPU_CORES := 10
else
  CPU_CORES := 7
endif
# Qt version to be used by MindForger
# MF_QT_VERSION := 5.9.9
MF_QT_VERSION := 5.15.2

#
# OS detection
#

# uname returns the operating system name: Darwin, Linux, etc.
UNAME := $(shell uname)
ifeq ($(UNAME), Darwin)
  # this sets QTDIR and PATH shell (!) and make environment variables on macOS
  QTDIR := /Users/dvorka/Qt/$(MF_QT_VERSION)/clang_64
  PATH := /Users/dvorka/Qt/$(MF_QT_VERSION)/clang_64/bin:/Library/Developer/CommandLineTools/usr/bin:/usr/bin:/bin:/usr/sbin:/sbin:/usr/local/bin:$(PATH)
endif


#
# targets
#


.PHONY: diagnostics
diagnostics:
	@echo "MindForger diagnostics:"
	@echo "  MINDFORGER_VERSION: $(MINDFORGER_VERSION)"
	@echo "  MINDFORGER_RELEASE_DIR: $(MINDFORGER_RELEASE_DIR)"
	@echo "  MF_MAKER_WORKING_DIR: $(MF_MAKER_WORKING_DIR)"
	@echo "  CLASS_NAME: $(CLASS_NAME)"
	@echo "  MF_LANG: $(MF_LANG)"
	@echo "  CPU_CORES: $(CPU_CORES)"
	@echo "  PATH: ${PATH}"
	@echo "  QTDIR: ${QTDIR}"


.PHONY: help
help: ## make targets help
	@echo " __  __ _           _ _____                         "
	@echo "|  \\/  (_)_ __   __| |  ___|__  _ __ __ _  ___ _ __ "
	@echo "| |\\/| | | '_ \\ / _\` | |_ / _ \\| '__/ _\` |/ _ \\ '__|"
	@echo "| |  | | | | | | (_| |  _| (_) | | | (_| |  __/ |   "
	@echo "|_|  |_|_|_| |_|\\__,_|_|  \\___/|_|  \\__, |\\___|_|   $(MINDFORGER_VERSION)"
	@echo "                                     |___/            "
	@echo "MindForger Swiss knife:"
	@grep -E '^[a-zA-Z0-9_-]+:.*?## .*$$' $(MAKEFILE_LIST) \
	| sort \
	| awk 'BEGIN {FS = ":.*?## "}; {printf "\033[36m%-30s\033[0m %s\n", $$1, $$2}'


.PHONY: clean
clean: ## clean build artifacts
	rm -vf ../app/mindforger ../app/*.o
	rm -vf ../lib/libmindforger.a
	rm -vf ../lib/test/src/mindforger-lib-unit-tests
	cd .. && make clean
	cd ../lib/test && make clean
	rm -rf $(CURDIR)/sanitize
	cd ../app/test/qt && rm -f mindforger-gui-tests Makefile *.o *.moc moc_predefs.h


.PHONY: clean-app
clean-app:
	rm -vf ../app/mindforger


.PHONY: git-subs-update
git-subs-update: ## update Git submodules
	@echo "Initializing sub-modules with cmark-gfm and other dependencies..."
	cd .. && git submodule update --init --recursive


../deps/cmark-gfm/build: git-subs-update
	@echo "Building cmark-gfm and other dependencies..."
	cd ../deps/cmark-gfm \
	&& mkdir -p build && cd build \
	&& cmake -DCMARK_TESTS=OFF -DCMARK_SHARED=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5 .. \
	&& cmake --build . \
	; cd ../../../build


.PHONY: gen-lib-class
gen-lib-class: ## generate lib C++ class skeleton: CLASS_NAME=My_Class
	@echo "Generating lib C++ class for name: $(CLASS_NAME)"
	./make/gen-cpp-class.py $(CLASS_NAME)


.PHONY: gen-ui-class
gen-ui-class: ## generate UI C++ class skeleton: CLASS_NAME=My_Class
	@echo "Generating UI C++ class for name: $(CLASS_NAME)"
	./make/gen-cpp-ui-class.py $(CLASS_NAME)


#
# build
#


../Makefile:
	@echo "Generating Makefile..."
	cd .. && qmake -r mindforger.pro ; cd build


../app/mindforger: ../Makefile
	@echo "Building MindForger executable w/ the current qmake configuration..."
	cd .. && make -j $(CPU_CORES) ; cd build
	@echo "If build succeeded, then MindForger executable can be found in:\n  ../app/mindforger"
	@echo ""
	ls -al ../app/mindforger


build: clean-app ../app/mindforger ## build MindForger w/ the current qmake configuration: production, or the one of the last build-dev, build-rc, ...
	ls -al ../app/mindforger


.PHONY: build-dev
build-dev: clean-app ## build development MindForger application binary w/ debug info
	@echo "Building DEV MindForger executable..."
	cd .. && qmake -r mindforger.pro CONFIG+=debug DEFINES+=DO_MF_DEBUG && make -j $(CPU_CORES) ; cd ..
ifeq ($(UNAME), Darwin)
	@echo "\nIf build succeeded, then MindForger executable can be found in:\n  app/mindforger.app/Contents/MacOS/mindforger"
	ls -al ../app/mindforger.app/Contents/MacOS/mindforger
else
	@echo "\nIf build succeeded, then MindForger executable can be found in:\n  app/mindforger"
	ls -al ../app/mindforger
endif

.PHONY: build-webkit
build-webkit: clean-app ## build MindForger application binary w/ legacy Qt WebKit instead of default Qt WebEngine (Linux only)
	@echo "Building MindForger executable with legacy Qt WebKit support..."
	@echo "Prerequisite: Qt WebKit must be installed: sudo apt-get install -y libqt5webkit5-dev"
	cd .. && qmake -r mindforger.pro CONFIG+=mfwebkit && make -j $(CPU_CORES) ; cd ..
	@echo "If build succeeded, then MindForger executable can be found in:\n  app/mindforger"
	ls -al ../app/mindforger


.PHONY: build-rc
build-rc: clean-app ## build RC MindForger application binary
	@echo "MindForger RC build..."
	cd .. && qmake CONFIG+=mfrc -r mindforger.pro && make -j $(CPU_CORES)
	@echo "If RC build succeeded, then MindForger executable can be found in:\n  app/mindforger"
	ls -al ../app/mindforger


.PHONY: build-ci
build-ci: clean-app ## build CI MindForger application binary
	@echo "MindForger CI build..."
	cd .. && qmake CONFIG+=mfci -r mindforger.pro && make -j $(CPU_CORES)
	@echo "If CI build succeeded, then MindForger executable can be found in:\n  app/mindforger"
	ls -al ../app/mindforger


#
# run
#


run: ../app/mindforger ## run MindForger built by 'build'
	# cd ../app && pwd && ./mindforger
	cd ../app && pwd && ./mindforger $(HOME)/mf-devel/library-trainer
	# cd ../app && pwd && ./mindforger $(HOME)/mf-devel/computer-hw.md
	# cd ../app && pwd && ./mindforger $(HOME)/mf-devel/bug-copy-image


run-rc: build-rc ## run MindForger RC build
	cd ../app && pwd && ./mindforger $(HOME)/mf-devel/library-trainer


run-ci: build-ci ## run MindForger CI build
	cd ../app && pwd && ./mindforger $(HOME)/mf-devel/library-trainer


run-dev: build-dev ## run MindForger development build
ifeq ($(UNAME), Darwin)
	cd ../app/mindforger.app/Contents/MacOS && ./mindforger /Users/dvorka/mf-devel/mf-copy
else
	cd ../app && pwd && ./mindforger $(HOME)/mf-devel/library-trainer
	# cd ../app && pwd && ./mindforger $(HOME)/mf-devel/computer-hw.md
	# cd ../app && pwd && ./mindforger $(HOME)/mf-devel/bug-copy-image
endif


ifeq ($(UNAME), Darwin)
run-gdb:
	@echo "ERROR: gdb is not supported on macOS - use: make build-dev && lldb ../app/mindforger.app/Contents/MacOS/mindforger"
	@exit 1
else
run-gdb: clean build-dev ## run MindForger using gdb (not on macOS)
	cd ../app && pwd && gdb --args ./mindforger $(HOME)/mf-devel/library-trainer
endif


run-production: build-rc ## run MindForger on the production knowledge base
	cd ../app && pwd && ./mindforger $(HOME)/mf


#
# DISTRIBUTION: Windows
#
# Targets below wrap the .bat scripts in build/windows/ (env.bat, build-*.bat,
# run-*.bat). They only work when run on Windows (e.g. from Git Bash with GNU
# Make installed via Chocolatey/winget) since they invoke MSVC/qmake/nmake.
#

.PHONY: win-build-cmake
win-build-cmake: ## Windows: build the cmark-gfm dependency (Release+Debug)
	cd windows && ./build-cmake.bat
	@echo "If build succeeded, then cmark-gfm libs can be found in:\n  ../deps/cmark-gfm/build/src/{Release,Debug}\n  ../deps/cmark-gfm/build/extensions/{Release,Debug}"

.PHONY: win-build-app
win-build-app: ## Windows: build MindForger release application (qmake + nmake)
	cd windows && ./build-app.bat
	@echo "If build succeeded, then MindForger executable can be found in:\n  ../app/release/mindforger.exe"
	@echo ""
	ls -al ../app/release/mindforger.exe

.PHONY: win-build-installer
win-build-installer: win-build-app ## Windows: build MindForger installer (windeployqt + Inno Setup)
	cd windows && ./build-installer.bat
	@echo "If build succeeded, then MindForger installer can be found in:\n  ../app/release/installer/mindforger-setup.exe"
	@echo ""
	ls -al ../app/release/installer/mindforger-setup.exe

.PHONY: win-build-unit-tests
win-build-unit-tests: ## Windows: build MindForger lib unit tests
	cd windows && ./build-unit-tests.bat
	@echo "If build succeeded, then unit tests executable can be found in:\n  ../lib/test/src/debug/mindforger-lib-unit-tests.exe"
	@echo ""
	ls -al ../lib/test/src/debug/mindforger-lib-unit-tests.exe

.PHONY: win-run-app
win-run-app: ## Windows: run the already-built MindForger release application
	@echo "Running:\n  ../app/release/mindforger.exe"
	cd windows && ./run-app.bat

.PHONY: win-run-unit-tests
win-run-unit-tests: win-build-unit-tests ## Windows: build and run MindForger lib unit tests
	cd windows && ./run-unit-tests.bat


#
# install
#


# Qt WebEngine is the default HTML rendering backend (see build-webkit target above
# for the legacy Qt WebKit alternative, which needs libqt5webkit5-dev instead)

.PHONY: devenv-ubuntu
devenv-ubuntu:
	sudo apt-get install build-essential zlib1g-dev libhunspell-dev libcurl4-gnutls-dev qtwebengine5-dev qttools5-dev-tools qt5-default ccache cmake


devenv-ubuntu-2204:
	sudo apt-get install build-essential zlib1g-dev libhunspell-dev libcurl4-gnutls-dev qtwebengine5-dev qttools5-dev-tools qtbase5-dev qt5-qmake ccache cmake


.PHONY: devenv-debian
devenv-debian: ## dev env for build/debian/debian-make-deb.sh, which is pinned to CONFIG+=mfwebkit (see build/debian/debian/control)
	sudo apt-get install build-essential zlib1g-dev libcurl4-gnutls-dev libhunspell-dev qtwebengine5-dev libqt5webkit5-dev qttools5-dev-tools ccache cmake debhelper


install-dev-local: ../deps/cmark-gfm/build ../Makefile ../lib/test/Makefile clean build-rc ## install MindForger RC build to ~/bin as 'mind' executable
	cp -vf ../app/mindforger ~/bin/mind
	~/bin/mind --version


#
# tools
#


.PHONY: l10n-update
l10n-update: ## update l10n strings of ALL languages from the source code (.ts)
	cd make && ./l10n-update-strings.sh


.PHONY: l10n-check
l10n-check: ## check that l10n strings of ALL languages are in sync (.ts)
	cd make && ./l10n-check-strings.py


.PHONY: l10n-release
l10n-release: ## compile l10n strings of ALL languages to binary catalogs (.qm)
	cd make && ./l10n-release-strings.sh


.PHONY: l10n
l10n: l10n-update l10n-check l10n-release ## update, check and compile l10n of ALL languages


.PHONY: l10n-edit
l10n-edit: ## edit l10n strings of ONE language in Qt Linguist: MF_LANG=en
	cd make && ./l10n-update-strings.sh && ./l10n-edit-and-release.sh $(MF_LANG)


.PHONY: localization
localization: l10n-edit ## DEPRECATED alias of l10n-edit - use l10n or l10n-edit instead


.PHONY: releng-version-find
releng-version-find: ## find occurrences of the previous version (MINDFORGER_PREVIOUS_MINOR_VERSION)
	cd .. && git grep -n -F "$(MINDFORGER_PREVIOUS_MINOR_VERSION)"


.PHONY: releng-version-set
releng-version-set: ## propagate lib/src/app_info.h version to all release/packaging files
	@echo "Setting version $(MINDFORGER_VERSION) ($(MINDFORGER_VERSION_MAJOR_MINOR)) in release/packaging files..."
	sed -i "s/^version: .*/version: $(MINDFORGER_VERSION_MAJOR_MINOR).{build}/" ../appveyor.yml
	sed -i "s/^export ARG_VERSION=.*/export ARG_VERSION=\"$(MINDFORGER_VERSION)\"/" debian/debian-make-deb.sh
	sed -i -E "s/^mindforger \([0-9]+\.[0-9]+\.[0-9]+(-[^)]*)\)/mindforger ($(MINDFORGER_VERSION)\1)/" debian/debian/changelog
	sed -i "s/^export MINDFORGER_VERSION=.*/export MINDFORGER_VERSION=\"$(MINDFORGER_VERSION)\"/" macos/env.sh
	sed -i "s/^version: .*/version: '$(MINDFORGER_VERSION)'/" snap/snapcraft.yaml
	sed -i -E "s|<release version=\"[^\"]+\" date=\"[^\"]+\"|<release version=\"$(MINDFORGER_VERSION)\" date=\"$$(date +%Y-%m-%d)\"|" flatpak/com.mindforger.MindForger.metainfo.xml
	sed -i "s/^export ARG_VERSION=.*/export ARG_VERSION=\"$(MINDFORGER_VERSION)\"/" tarball/tarball-build.sh
	sed -i -E "s/^mindforger \([0-9]+\.[0-9]+\.[0-9]+(-[^)]*)\)/mindforger ($(MINDFORGER_VERSION)\1)/" ubuntu/debian/changelog
	sed -i -E "s/^pkgver=.*/pkgver=$(MINDFORGER_VERSION)/; s/^pkgrel=.*/pkgrel=1/" arch/PKGBUILD
	sed -i -E "s/^(\tpkgver = ).*/\1$(MINDFORGER_VERSION)/; s/^(\tpkgrel = ).*/\11/; s/#tag=[0-9.]+$$/#tag=$(MINDFORGER_VERSION)/" arch/.SRCINFO
	@echo "Done. Review changes with: git diff"

.PHONY: releng-gh-downloads
releng-gh-downloads: ## show GitHub downloads count w/ optional VERSION=x.y.z release var
	./make/gh-release-downloads.sh dvorka/mindforger $(if $(VERSION),$(VERSION),$(MINDFORGER_PREVIOUS_MINOR_VERSION))

.PHONY: releng-pad-refresh
releng-pad-refresh: ## refresh PAD.xml release fields (version, date, changelog, installer size)
	./make/distro-pad-refresh.py


../lib/test/Makefile:
	@echo "Generating lib test Makefile..."
	cd ../lib/test && qmake -r mindforger-lib-unit-tests.pro ; cd ../../build


test-lib: clean ## compile and run lib/ unit tests
	cd make && ./test-lib-units.sh


.PHONY: test-lib-valgrind
test-lib-valgrind: clean ## compile and run lib/ unit tests w/ Valgrind to check memory leaks
	@command -v valgrind > /dev/null || { echo "ERROR: Valgrind not found - install it e.g. using: sudo apt install valgrind"; exit 1; }
	cd make && OPTION_RUN_VALGRIND=yes ./test-lib-units.sh


# static analysis and sanitizers - LINT_BASE is the branch to compare with
# (uncommitted changes and new files which are not in Git yet are checked too)
# the same as in CI (.github/workflows/build-ubuntu.yml): lines which pass against
# another branch might fail there
LINT_BASE ?= origin/master
LINT_CPUS ?= 4
TEST ?= *
# inside of the repository and ignored by Git: nothing is created outside of it
SANITIZE_DIR ?= $(CURDIR)/sanitize
SANITIZE_FLAGS = -O0 -g1 -fsanitize=address,undefined -fno-omit-frame-pointer
LINT_STYLE_FILES = 'lib/*.cpp' 'lib/*.h' 'app/*.cpp' 'app/*.h'
LINT_FILES = $(shell cd .. && git diff --merge-base --name-only --diff-filter=d $(LINT_BASE) -- 'lib/src/*.cpp'; git ls-files -o --exclude-standard -- 'lib/src/*.cpp')
LINT_CXX_DIRS = $(shell echo | g++ -xc++ -E -v - 2>&1 | sed -n '/<...>/,/End of/p' | grep '^ ' | sed 's/^ /-isystem /')

.PHONY: lint-base
lint-base: # comparison w/ a branch which does not exist would find no errors
	@git rev-parse -q --verify '$(LINT_BASE)^{commit}' > /dev/null || { echo "ERROR: LINT_BASE $(LINT_BASE) not found"; exit 1; }


.PHONY: lint-style
lint-style: lint-base ## check lines added since LINT_BASE=origin/master: length, tabs, trailing whitespace
	@cd .. && { git diff --merge-base -U0 $(LINT_BASE) -- $(LINT_STYLE_FILES); \
	    git ls-files -o -z --exclude-standard -- $(LINT_STYLE_FILES) \
	        | xargs -0 -r -I{} git diff --no-index -U0 /dev/null {}; } | awk '\
	    /^\+\+\+ /{f=substr($$2,3)} \
	    /^@@/{split($$3,a,","); n=substr(a[1],2)-1} \
	    /^\+/ && !/^\+\+\+ /{n++; l=substr($$0,2); \
	        if(length(l)>88 || l ~ /[ \t]$$/ || l ~ /\t/) {print f":"n": "length(l); e++}} \
	    END{if(e) {print "ERROR: "e" lines"; exit 1} print "DONE"}'


.PHONY: lint-tidy
lint-tidy: lint-base ## clang-tidy of lib/ files changed since LINT_BASE=origin/master
	@command -v clang-tidy > /dev/null || { echo "ERROR: clang-tidy not found"; exit 1; }
	cd .. && printf '%s\n' $(LINT_FILES) | xargs -P $(LINT_CPUS) -I{} clang-tidy --quiet \
	    --checks='-*,clang-analyzer-*,bugprone-*,performance-*,-clang-analyzer-optin.performance.Padding,-bugprone-easily-swappable-parameters,-bugprone-narrowing-conversions,-bugprone-implicit-widening-of-multiplication-result,-bugprone-branch-clone,-performance-noexcept-move-constructor' \
	    {} -- -std=gnu++14 $(LINT_CXX_DIRS) -Ilib -Ilib/src -Ideps/cmark-gfm/src -Ideps/cmark-gfm/extensions -Ideps/cmark-gfm/build/src -Ideps/cmark-gfm/build/extensions -DMF_MD_2_HTML_CMARK -DCMARK_GFM_STATIC_DEFINE


.PHONY: test-lib-sanitize
test-lib-sanitize: ## incremental build + lib/ unit tests w/ ASAN and UBSAN: TEST='CaveTestCase.*'
	mkdir -p $(SANITIZE_DIR)/lib/test
	cd $(SANITIZE_DIR)/lib/test && qmake -r $(CURDIR)/../lib/test/mindforger-lib-unit-tests.pro CONFIG+=mfnoccache \
	    "QMAKE_CXXFLAGS_RELEASE=$(SANITIZE_FLAGS)" "QMAKE_LFLAGS+=-fsanitize=address,undefined"
	$(MAKE) -C $(SANITIZE_DIR)/lib/test -j $(LINT_CPUS)
	cd $(SANITIZE_DIR)/lib/test/src && M8R_GIT_PATH=$(abspath $(CURDIR)/..) \
	    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ./mindforger-lib-unit-tests --gtest_filter='$(TEST)'


.PHONY: test-lib-memcheck
test-lib-memcheck: ## Valgrind of selected lib/ unit tests w/o clean: TEST='CaveTestCase.*'
	@command -v valgrind > /dev/null || { echo "ERROR: Valgrind not found"; exit 1; }
	cd ../lib/test && $(MAKE) -j $(LINT_CPUS)
	cd ../lib/test/src && M8R_GIT_PATH=$(abspath $(CURDIR)/..) valgrind -q --leak-check=full \
	    --errors-for-leak-kinds=definite --error-exitcode=1 ./mindforger-lib-unit-tests --gtest_filter='$(TEST)'


.PHONY: test-app
test-app: ## incremental build + offscreen GUI tests (Linux only)
	cd .. && $(MAKE) -j $(LINT_CPUS)
	cd ../app/test/qt && qmake mindforger-gui-tests.pro && rm -f mindforger-gui-tests && $(MAKE)
	cd ../app/test/qt && ./mindforger-gui-tests


.PHONY: verify
verify: lint-style lint-tidy test-lib-sanitize ## all checks before a push


.PHONY: distro-work-clean
distro-work-clean:
	rm -rvf $(MF_MAKER_WORKING_DIR)


$(MF_MAKER_WORKING_DIR):
	mkdir -vp $(MF_MAKER_WORKING_DIR)


$(MINDFORGER_RELEASE_DIR):
	mkdir -v $(MINDFORGER_RELEASE_DIR) || echo "$(MINDFORGER_RELEASE_DIR) already exists"


distro-tarball: distro-work-clean $(MF_MAKER_WORKING_DIR) $(MINDFORGER_RELEASE_DIR) ## build tarball distribution
	@echo "Building TARBALL distribution..."
	mkdir -vp $(MF_MAKER_WORKING_DIR)
	cp -vf ./tarball/tarball-build.sh $(MF_MAKER_WORKING_DIR) && cd $(MF_MAKER_WORKING_DIR) && ./tarball-build.sh
	cp -vf $(MF_MAKER_WORKING_DIR)/`cd $(MF_MAKER_WORKING_DIR) && ls -d mindforger*`/mindforger_$(MINDFORGER_VERSION)_tarball.tgz $(MINDFORGER_RELEASE_DIR)


distro-deb: distro-work-clean $(MF_MAKER_WORKING_DIR) $(MINDFORGER_RELEASE_DIR) ## build Debian distribution
	@echo "Building DEB distribution..."
	mkdir -vp $(MF_MAKER_WORKING_DIR)
	cp -vf ./debian/debian-make-deb.sh $(MF_MAKER_WORKING_DIR) && cd $(MF_MAKER_WORKING_DIR) && ./debian-make-deb.sh
	cp -vf $(MF_MAKER_WORKING_DIR)/`cd $(MF_MAKER_WORKING_DIR) && ls -d mindforger*`/mindforger_$(MINDFORGER_VERSION)-1_amd64.deb $(MINDFORGER_RELEASE_DIR)


#
# DISTRIBUTION: macOS
#

.PHONY: distro-dmg
distro-dmg: ## build macOS Disk iMaGe .dmg package
	@echo "Building .dmg package..."
	cd macos && ./mindforger-build.sh && ./dmg-package-build.sh


#
# DISTRIBUTION: Debian
#
# MindForger Debian PPAs @ https://www.mindforger.com/debian-ppa/<codename>/
# - one PPA per Debian release, managed by aptly, signed by MindForger GPG key
# - Debian releases: debian/debian-releases.conf
# - .deb packages are built in Docker: docker/debian-deb/
# - see debian/README.md for the whole release process
#
# Parameters:
#   DEBIAN_RELEASE ... Debian release codename e.g. trixie
#   MF_VERSION     ... MindForger version e.g. 2.5.0 (default: current version)
#

.PHONY: devenv-debian-ppa
devenv-debian-ppa: ## dev env for Debian PPA management (aptly, Docker is expected to be installed)
	sudo apt-get install aptly gnupg curl dpkg-dev

.PHONY: distro-debian-deb
distro-debian-deb: ## build .deb in Docker for DEBIAN_RELEASE=trixie (default: all supported releases)
	./docker/debian-deb/build-deb.sh $(or $(DEBIAN_RELEASE),supported)

.PHONY: distro-debian-ppa-add
distro-debian-ppa-add: ## add MF .deb to Debian PPA: DEBIAN_RELEASE=trixie MF_VERSION=2.5.0
	./debian/debian-ppa.sh add $(DEBIAN_RELEASE) $(MF_VERSION)

.PHONY: distro-debian-ppa-update
distro-debian-ppa-update: ## replace MF .deb in Debian PPA: DEBIAN_RELEASE=trixie MF_VERSION=2.5.0
	./debian/debian-ppa.sh update $(DEBIAN_RELEASE) $(MF_VERSION)

.PHONY: distro-debian-ppa-remove
distro-debian-ppa-remove: ## remove MF .deb from Debian PPA: DEBIAN_RELEASE=trixie MF_VERSION=2.5.0
	./debian/debian-ppa.sh remove $(DEBIAN_RELEASE) $(MF_VERSION)

.PHONY: distro-debian-ppa-sync
distro-debian-ppa-sync: ## rebuild and re-sign Debian PPA(s) from .deb archive: DEBIAN_RELEASE=trixie (default: all)
	./debian/debian-ppa.sh sync $(or $(DEBIAN_RELEASE),all)

.PHONY: distro-debian-ppa-list
distro-debian-ppa-list: ## list archive/PPA paths and MF versions: DEBIAN_RELEASE=trixie (default: all)
	./debian/debian-ppa.sh list $(DEBIAN_RELEASE)

.PHONY: distro-debian-ppa-index
distro-debian-ppa-index: ## regenerate index.html pages of Debian PPAs (releases table, installation, signing key)
	./debian/debian-ppa.sh index

.PHONY: distro-debian-ppa-verify
distro-debian-ppa-verify: ## install MF from local Debian PPA in Docker: DEBIAN_RELEASE=trixie (default: all supported)
	./debian/debian-ppa.sh verify $(or $(DEBIAN_RELEASE),supported)

.PHONY: distro-debian-ppa-key-check
distro-debian-ppa-key-check: ## check validity of the GPG key which signs Debian PPAs
	./debian/debian-ppa.sh key-check

.PHONY: distro-debian-add-new-version
distro-debian-add-new-version: ## build current MF version .debs and add them to ALL supported Debian PPAs
	./debian/debian-ppa.sh key-check
	./docker/debian-deb/build-deb.sh supported
	./debian/debian-ppa.sh release $(MINDFORGER_VERSION)
	./debian/debian-ppa.sh verify supported
	@echo "DONE: MindForger $(MINDFORGER_VERSION) added to supported Debian PPAs"
	@echo "NEXT: upload MF_DEBIAN_PPA_DIR (see the configuration printed above) to https://www.mindforger.com/debian-ppa/ (see debian/README.md)"


#
# DISTRIBUTION: Arch Linux:
#
# Reference PKGBUILD for AUR - see arch/README.md.
#

.PHONY: distro-arch-pkg
distro-arch-pkg: ## build, namcap and install Arch package from arch/PKGBUILD in Docker (1st run builds Qt WebKit chain from AUR - ~40 min)
	./docker/arch/build-pkg.sh pkg

.PHONY: distro-arch-srcinfo
distro-arch-srcinfo: ## regenerate arch/.SRCINFO from arch/PKGBUILD in Docker
	./docker/arch/build-pkg.sh srcinfo


#
# DISTRIBUTION: Fedora
#
# MindForger Fedora COPR @ https://copr.fedorainfracloud.org/coprs/dvorka/mindforger/
# - COPR builds, hosts and signs the dnf repository for all supported Fedora releases
# - Fedora releases: fedora/fedora-releases.conf
# - .rpm packages are built locally in Docker: docker/fedora-rpm/
# - see fedora/README.md for the one-time setup and the whole release process
#
# Parameters:
#   FEDORA_RELEASE ... Fedora release number e.g. 44 (default: all supported)
#

.PHONY: distro-fedora-srpm
distro-fedora-srpm: ## build source .rpm for COPR (in Docker)
	./fedora/fedora-copr.sh srpm

.PHONY: distro-fedora-rpm
distro-fedora-rpm: ## build .rpm in Docker for FEDORA_RELEASE=44 (default: all supported releases)
	./fedora/fedora-copr.sh rpm $(or $(FEDORA_RELEASE),supported)

.PHONY: distro-fedora-copr-release
distro-fedora-copr-release: ## build current MF version in COPR for all supported Fedora releases and download .rpms
	./fedora/fedora-copr.sh release

.PHONY: distro-fedora-copr-verify
distro-fedora-copr-verify: ## install MF from COPR in Docker: FEDORA_RELEASE=44 (default: all supported releases)
	./fedora/fedora-copr.sh verify $(or $(FEDORA_RELEASE),supported)

.PHONY: distro-fedora-copr-token-check
distro-fedora-copr-token-check: ## check validity of the COPR API token
	./fedora/fedora-copr.sh token-check

.PHONY: distro-fedora-add-new-version
distro-fedora-add-new-version: ## build current MF version .rpms locally, then in COPR for ALL supported Fedora releases and verify
	./fedora/fedora-copr.sh token-check
	./fedora/fedora-copr.sh rpm supported
	./fedora/fedora-copr.sh release
	./fedora/fedora-copr.sh verify supported
	@echo "DONE: MindForger $(MINDFORGER_VERSION) released to Fedora COPR"
	@echo "NEXT: attach MF_FEDORA_RPM_DIR/copr/*.rpm (see the configuration printed above) to the GitHub release"


#
# DISTRIBUTION: Snap package (local builds only)
#
# Prerequisites:
#   sudo snap install snapcraft --classic
#   sudo snap install lxd
#   sudo lxd init --auto
#   sudo usermod -aG lxd $USER
#
# build/snap/snapcraft.yaml is the STRICT manifest (Snap Store). distro-snap-classic
# derives the classic manifest (downloadable/sideloaded release) from it via
# build/snap/apply-classic.sh - never hand-edit a classic variant directly.
#

.PHONY: distro-snap-clean
distro-snap-clean: ## remove locally built Snap relics (packed .snap + build-copy snapcraft.yaml) so a stale one is never picked up by mistake
	@echo "Removing locally built Snap artifacts..."
	rm -vf ../mindforger_*.snap
	rm -vf ../snapcraft.yaml


.PHONY: distro-snap
distro-snap: distro-snap-clean ## build strict Snap package for the Snap Store (LXD required)
	@echo "Building Snap $(MINDFORGER_VERSION) ..."
	cd .. && make clean && cd build
	cp -vf snap/snapcraft.yaml ../snapcraft.yaml
	sed -i "s/^version: .*/version: '$(MINDFORGER_VERSION)'/" ../snapcraft.yaml
	cd .. && snapcraft clean && snapcraft pack


.PHONY: distro-snap-wip
distro-snap-wip: ## debug Snap build w/o clean up, but w/ incremental build
	@echo "Building Snap $(MINDFORGER_VERSION) ..."
	cp -vf snap/snapcraft.yaml ../snapcraft.yaml
	sed -i "s/^version: .*/version: '$(MINDFORGER_VERSION)'/" ../snapcraft.yaml
	cd .. && snapcraft pack --debug


.PHONY: distro-snap-classic
distro-snap-classic: distro-snap-clean ## build classic Snap package for downloadable GitHub Release (LXD required)
	@echo "Building classic Snap $(MINDFORGER_VERSION) ..."
	cd .. && make clean && cd build
	cp -vf snap/snapcraft.yaml ../snapcraft.yaml
	sed -i "s/^version: .*/version: '$(MINDFORGER_VERSION)'/" ../snapcraft.yaml
	./snap/apply-classic.sh ../snapcraft.yaml
	cd .. && snapcraft clean && snapcraft pack


.PHONY: distro-snap-remove
distro-snap-remove: ## remove locally installed Snap (requires sudo)
	@echo "Removing Snap package..."
	sudo snap remove mindforger || true
	@echo "DONE Snap removed"


.PHONY: distro-snap-install
distro-snap-install: distro-snap-remove distro-snap ## build and install the STRICT Snap locally (for testing, requires sudo)
	@echo "Installing strict Snap package locally..."
	@SNAP_FILE=$$(ls ../mindforger_*.snap 2>/dev/null | head -1); \
	if [ -z "$$SNAP_FILE" ]; then \
		echo "Error: Snap package not found. Run 'make distro-snap' first."; \
		exit 1; \
	fi; \
	echo "Note: this command requires sudo privileges for snap install"; \
	sudo snap install --dangerous "$$SNAP_FILE"; \
	echo "DONE Snap installed. Run with: mindforger"


.PHONY: distro-snap-install-classic
distro-snap-install-classic: distro-snap-remove distro-snap-classic ## build and install the CLASSIC Snap locally (for testing, requires sudo)
	@echo "Installing classic Snap package locally..."
	@SNAP_FILE=$$(ls ../mindforger_*.snap 2>/dev/null | head -1); \
	if [ -z "$$SNAP_FILE" ]; then \
		echo "Error: Snap package not found. Run 'make distro-snap-classic' first."; \
		exit 1; \
	fi; \
	echo "Note: this command requires sudo privileges for snap install"; \
	sudo snap install --dangerous --classic "$$SNAP_FILE"; \
	echo "DONE Snap installed. Run with: mindforger"


.PHONY: distro-snap-path
distro-snap-path: ## show path to the last built Snap package
	@ls -1 ../mindforger_*.snap 2>/dev/null || echo "No Snap package built yet"


.PHONY: distro-snap-upload
distro-snap-upload: distro-snap ## upload strict Snap package to the Snap Store (amd64)
	@echo "Uploading Snap package to the Snap Store..."
	snapcraft upload --release=stable ../mindforger_$(MINDFORGER_VERSION)_amd64.snap


#
# DISTRIBUTION: Flatpak package (local builds only)
#
# The bundle built here is the one uploaded to a GitHub Release - it is NOT the
# Flathub-hosted build.
#
# Prerequisites:
#   sudo apt install flatpak flatpak-builder   # or dnf/pacman/zypper equivalent
#   flatpak remote-add --if-not-exists --user flathub \
#       https://flathub.org/repo/flathub.flatpakrepo
#   flatpak install --user flathub \
#       org.kde.Platform//5.15-24.08 org.kde.Sdk//5.15-24.08 \
#       io.qt.qtwebengine.BaseApp//5.15-24.08
#
# build/flatpak/com.mindforger.MindForger.yaml is the manifest - Qt 5.15 comes from
# the KDE runtime, Qt WebEngine from Flathub's shared Qt WebEngine base app.
#

.PHONY: distro-flatpak-clean
distro-flatpak-clean: ## remove locally built Flatpak relics (build dir, OSTree repo, bundle) so a stale one is never picked up by mistake
	./flatpak/clean.sh


.PHONY: distro-flatpak-build
distro-flatpak-build: ## build Flatpak bundle for downloadable GitHub Release (flatpak-builder required)
	@echo "Building Flatpak $(MINDFORGER_VERSION) ..."
	./flatpak/build-flatpak.sh


.PHONY: distro-flatpak-path
distro-flatpak-path: ## show path to the last built Flatpak bundle
	@ls -1 ../distro/flatpak/mindforger-*.flatpak 2>/dev/null || echo "No Flatpak bundle built yet"


.PHONY: distro-flatpak-remove
distro-flatpak-remove: ## remove locally installed Flatpak
	@echo "Removing Flatpak package..."
	flatpak uninstall --user -y com.mindforger.MindForger || true
	@echo "DONE Flatpak removed"


.PHONY: distro-flatpak-install
distro-flatpak-install: distro-flatpak-build ## build and install the Flatpak locally (user scope, for testing)
	@echo "Installing Flatpak bundle locally..."
	@BUNDLE="../distro/flatpak/mindforger-$(MINDFORGER_VERSION).flatpak"; \
	if [ ! -f "$$BUNDLE" ]; then \
		echo "Error: Flatpak bundle $$BUNDLE not found. Run 'make distro-flatpak-build' first."; \
		exit 1; \
	fi; \
	flatpak install --user --reinstall -y "$$BUNDLE"; \
	echo "DONE Flatpak installed. Run with: flatpak run com.mindforger.MindForger"


.PHONY: distro-flatpak-run
distro-flatpak-run: ## run the locally installed Flatpak
	flatpak run com.mindforger.MindForger


#
# DISTRIBUTION: winget (Windows Package Manager)
#
# Prerequisites and full walkthrough: see build/winget/README.md
#
# Per-release sequence - run AFTER the GitHub release (with the Windows installer
# asset) is live:
#   make distro-winget-from-release VERSION=x.y.z
#   make distro-winget-validate     VERSION=x.y.z
#   make distro-winget-submit-pr    VERSION=x.y.z WINGET_PKGS_DIR=C:\path\to\winget-pkgs
#

.PHONY: distro-winget-from-release
distro-winget-from-release: ## look up the Windows installer on a GitHub release, hash it, and generate winget manifests (VERSION required)
	powershell.exe -NoProfile -ExecutionPolicy Bypass -File winget/generate-from-release.ps1 -Version $(VERSION)

.PHONY: distro-winget-validate
distro-winget-validate: ## validate generated winget manifests locally (VERSION required)
	winget validate --manifest ../distro/winget/manifests/m/MartinDvorak/MindForger/$(VERSION)

.PHONY: distro-winget-submit-pr
distro-winget-submit-pr: ## copy manifests to winget-pkgs fork, commit signed, push, open PR (VERSION and WINGET_PKGS_DIR required)
	powershell.exe -NoProfile -ExecutionPolicy Bypass -File winget/submit-pr.ps1 -Version $(VERSION) -WingetPkgsDir "$(WINGET_PKGS_DIR)"

.PHONY: distro-winget-hash-url
distro-winget-hash-url: ## print SHA256 of the published Windows installer without generating manifests (VERSION required)
	powershell.exe -NoProfile -ExecutionPolicy Bypass -File winget/sha256-from-url.ps1 -Version $(VERSION)


#
# tools
#

.PHONY: distro-tarball-deb-clean
distro-tarball-deb-clean:
	rm -rvf $(MINDFORGER_RELEASE_DIR)


.PHONY: distro-tarball-deb
distro-tarball-deb: distro-tarball-deb-clean $(MINDFORGER_RELEASE_DIR) distro-tarball distro-deb ## build tarball and Debian distributions to a clean release directory
	@echo "DONE: tarball and Debian distributions of $(MINDFORGER_VERSION)"


.PHONY: doc-to-wiki
doc-to-wiki: ## mindforger-documentation to mindforger.wiki
	cd doc && ./mf-doc-to-wiki.py


www-live: ## start the local web server for the www.mindforger.com
	@echo "Starting local web server for www.mindforger.com..."
	# GitHub repository: dvorka/my-webs
	cd ../../../../webs/www.mindforger.com/www && python3 -m http.server 8000


.PHONY: doc-api-reference
api-reference: ## generate Doxygen source code documentation
	cd doxygen && doxygen ./mindforger.cfg


.PHONY: statistic
statistic: ## show source code statistic
	cd make && ./statistic.sh


# eof
