/*
 filesystem_persistence.cpp     MindForger thinking notebook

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
#include "filesystem_persistence.h"

#include "../representations/cave/cave_outline_representation.h"

#include <sys/stat.h>

using namespace std;

namespace m8r {

string FilesystemPersistence::getUniqueDirOrFileName(
    const string& directory,
    const string* text,
    const string& extension
) {
    const string path = directory + FILE_PATH_SEPARATOR + normalizeToNcName(*text, '-');
    string fullname = path + extension;
    // .cave w/o its Markdown has claims of another O - a new O must neither adopt nor
    // overwrite it
    for(int discriminator=1;
        isDirectoryOrFileExists(fullname.c_str())
        || isFile(CaveOutlineRepresentation::sidecarPath(fullname).c_str());
        discriminator++)
    {
        fullname = path + "-" + std::to_string(discriminator) + extension;
    }
    return fullname;
}

FilesystemPersistence::FilesystemPersistence(MarkdownOutlineRepresentation& mdRepresentation, HtmlOutlineRepresentation& htmlRepresentation)
    : mdRepresentation(mdRepresentation), htmlRepresentation(htmlRepresentation)
{
}

FilesystemPersistence::~FilesystemPersistence()
{
}

void FilesystemPersistence::load(Stencil* stencil)
{
    if(stencil) {
        ifstream t{stencil->getFilePath()};
        string* str = new string{};
        t.seekg(0, std::ios::end);
        str->reserve(t.tellg());
        t.seekg(0, std::ios::beg);
        str->assign((std::istreambuf_iterator<char>(t)), std::istreambuf_iterator<char>());

        stencil->setContent(str);
    }
}

string FilesystemPersistence::createFileName(
    const string& directory,
    const string* text,
    const string& extension
) {
    return FilesystemPersistence::getUniqueDirOrFileName(
        directory, text, extension
    );
}

bool FilesystemPersistence::isWriteable(const string& outlineKey)
{
    MF_DEBUG("Checking writeability of O: " << outlineKey << endl);
    if(!outlineKey.size()) {
        MF_DEBUG("  O key is empty" << endl);
        return false;
    }
    // APPEND mode ensures that content of the file will NOT be erased on open + close
    ofstream out(outlineKey, ofstream::out | ofstream::app);
    if(!out.is_open()) {
        MF_DEBUG("  O is RD_ONLY" << endl);
        return false;
    }
    MF_DEBUG("  O opened: " << boolalpha << out.is_open() << endl);
    out.close();
    return true;
}

bool FilesystemPersistence::save(Outline* outline)
{
    bool saved{false};
    string* text = mdRepresentation.to(outline);
    if(text!=nullptr) {
        MF_DEBUG("Saving O: " << outline->getKey() << endl);

        // self-heal: an O's missing parent directory
        string directory{}, file{};
        pathToDirectoryAndFile(outline->getKey(), directory, file);
        if(directory.size() && !isDirectoryOrFileExists(directory.c_str())) {
            createDirectory(directory);
        }

        saved = stringToFile(outline->getKey(), *text);
        if(saved) {
            MF_DEBUG("O saved: " << outline->getKey() << endl);

            outline->clearDirty();
        } else {
            // stringToFile() reports the reason
            cerr << "Error: unable to save O '" << outline->getKey() << "'" << endl;
        }
        delete text;
    }
    return saved;
}

bool FilesystemPersistence::saveAsHtml(Outline* outline, const string& fileName)
{
    string* text = new string{};
    htmlRepresentation.to(
        outline,
        text,
        true,
        false,
        true,
        false
    );
    bool saved = stringToFile(fileName, *text);
    delete text;

    return saved;
}

bool FilesystemPersistence::saveAsMarkdown(Outline* outline, const string& fileName)
{
    string* text = mdRepresentation.to(outline);
    if(text == nullptr) {
        cerr
            << "Error: unable to serialize O '" << outline->getKey()
            << "' to Markdown" << endl;
        return false;
    }

    bool saved = stringToFile(fileName, *text);
    delete text;

    return saved;
}

} // m8r namespace
