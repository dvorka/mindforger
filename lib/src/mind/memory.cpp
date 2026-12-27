/*
 memory.cpp     MindForger thinking notebook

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
#include "memory.h"

#include "../gear/string_utils.h"

using namespace std;
using namespace m8r::filesystem;


namespace m8r {

Memory::Memory(
        Configuration& configuration,
        Ontology& ontology,
        HtmlOutlineRepresentation& htmlRepresentation)
    : config{configuration},
      ontology{ontology},
      mdRepresentation{htmlRepresentation.getMarkdownRepresentation()},
      persistence(new FilesystemPersistence{mdRepresentation, htmlRepresentation}),
      twikiRepresentation{mdRepresentation, persistence},
      csvRepresentation{},
      limbo{},
      caveRepresentation{},
      semantics{ontology, outlines}
{
    cache = true;
    mindScope = nullptr;
}

vector<Stencil*>& Memory::getStencils(ResourceType type)
{
    switch(type) {
    case ResourceType::OUTLINE:
        return outlineStencils;
    case ResourceType::NOTE:
        return noteStencils;
    default:
        throw MindForgerException{"Unknown stencil type"};
    }
}

void Memory::learn()
{
    aware = true;

    repositoryIndexer.index(config.getActiveRepository());

#ifdef DO_MF_DEBUG
    MF_DEBUG(endl << "LEARNING repository in mode " << config.getActiveRepository()->getMode() << ":");
    auto begin = chrono::high_resolution_clock::now();
#endif

    if(config.getActiveRepository()->getMode() == Repository::RepositoryMode::REPOSITORY) {
        MF_DEBUG(endl << "Markdown files:");
        for(const string* markdownFile:repositoryIndexer.getMarkdownFiles()) {
            learnFile(*markdownFile);
        }

#ifdef MF_WIP
        MF_DEBUG(endl << "PDF files:");
        for(const string* pdfFile:repositoryIndexer.getPdfFiles()) {
            MF_DEBUG(endl << "  '" << *pdfFile << "'");

            /*
            string INFO_DESCRIPTOR_EXT{".M1ndF0rg3r.md"};
            string INFO_DESCRIPTOR_SEPARATOR{"--- m1ndf0rg3r ---"}; // TODO followed by path

            // lookup/generate PDF descriptors
            string pdfDescriptorPath{*pdfFile};
            pdfDescriptorPath.append(INFO_DESCRIPTOR_EXT);

            string descriptorTitle{};
            string descriptorDescription{};
            */
        }

        MF_DEBUG(endl << "TXT files:");
        for(const string* textFile:repositoryIndexer.getTextFiles()) {
            MF_DEBUG(endl << "  '" << *textFile << "'");
        }
#endif

        MF_DEBUG(endl << "Outline stencils:");
        for(const string* file:repositoryIndexer.getOutlineStencilsFileNames()) {
            Stencil* stencil = new Stencil{*file, ResourceType::OUTLINE};
            persistence->load(stencil);
            outlineStencils.push_back(stencil);
            MF_DEBUG(endl << "  " << stencil->getFilePath());
        }

        MF_DEBUG(endl << "Note stencils:");
        for(const string* file:repositoryIndexer.getNoteStencilsFileNames()) {
            Stencil* stencil = new Stencil{*file, ResourceType::NOTE};
            persistence->load(stencil);
            noteStencils.push_back(stencil);
            MF_DEBUG(endl << "  " << stencil->getFilePath());
        }

        MF_DEBUG(endl);
        // IMPROVE consider repositoryIndexer.clean() to save memory
    } else {
        MF_DEBUG(endl << "Single markdown file: " << repositoryIndexer.getMarkdownFiles().size());
        if(repositoryIndexer.getMarkdownFiles().size() == 1) {
            const string* markdownFile = *repositoryIndexer.getMarkdownFiles().begin();
            Outline* outline = mdRepresentation.outline(File(*markdownFile));
            MF_DEBUG(endl << "  '" << *markdownFile << "' format " << (outline->getFormat()==MarkdownDocument::Format::MINDFORGER?"MF":"MD"));

            // MD file format determines repository type
            repositoryIndexer.getRepository()->setMode(Repository::RepositoryMode::FILE);
            if(outline->getFormat() == MarkdownDocument::Format::MINDFORGER) {
                repositoryIndexer.getRepository()->setType(Repository::RepositoryType::MINDFORGER);
            } else {
                repositoryIndexer.getRepository()->setType(Repository::RepositoryType::MARKDOWN);
            }

            if(outline->isVirgin()) {
                MF_DEBUG(endl << "    VIRGIN ~ most probably wrongly parsed > SKIPPING it");
                delete outline;
            } else {
                learnOutline(outline);
            }

            MF_DEBUG(endl);
        } // else wrong number of files (typically none)
    }

    // open world: unknown semantic terms are defined in the Ontology O - repositories
    // only
    semantics.setMemoryPath(
        config.getActiveRepository()->getMode()
                == Repository::RepositoryMode::REPOSITORY
            ? config.getMemoryPath()
            : string{});
    findDeletedOntology();
    findLostFiles();
    semantics.invalidate();

#ifdef DO_MF_DEBUG
    auto end = chrono::high_resolution_clock::now();
    MF_DEBUG("LEARNED in " << chrono::duration_cast<chrono::microseconds>(end-begin).count()/1000.0 << "ms" << endl);
#endif
}

void Memory::amnesia()
{
    aware = false;

    repositoryIndexer.clear();

    // IMPROVE reset ontology i.e. clear custom types & keep only default ontology
    // ontology.reset();

    for(Outline*& outline:outlines) {
        delete outline;
    }
    outlines.clear();
    outlinesMap.clear();
    semantics.invalidate();

    for(Outline*& outline:limboOutlines) {
        delete outline;
    }
    limboOutlines.clear();

    for(Stencil*& stencil:outlineStencils) {
        delete stencil;
    }
    outlineStencils.clear();

    for(Stencil*& stencil:noteStencils) {
        delete stencil;
    }
    noteStencils.clear();
}

Outline* Memory::createOutline(Stencil* stencil)
{
    if(stencil && ResourceType::OUTLINE==stencil->getType()) {
        return mdRepresentation.outline(File(stencil->getFilePath()));
    } else {
        return nullptr;
    }
}

bool Memory::learnOutlineTWiki(const string& twikiFileName, const string& outlineFileName)
{
    return twikiRepresentation.outline(File{twikiFileName}, File{outlineFileName});
}

Outline* Memory::learnNotebookTree(const string& filePath)
{
    return mdRepresentation.outline(File{filePath});
}

Note* Memory::createNote(Stencil* stencil)
{
    if(stencil && ResourceType::NOTE==stencil->getType()) {
        return mdRepresentation.note(File(stencil->getFilePath()));
    } else {
        return nullptr;
    }
}

bool Memory::canRemember(const std::string& outlineKey)
{
    const bool writeable = persistence->isWriteable(outlineKey);
    // permissions might have been changed since the start
    if(Outline* o = getOutline(outlineKey)) {
        o->setReadOnly(!writeable);
    }
    return writeable;
}

void Memory::remember(const std::string& outlineKey)
{
    Outline* o;
    if((o=getOutline(outlineKey)) != nullptr) {
        o->makeModified();
        o->checkAndFixProperties();
        rememberOutline(o);
    } else {
        throw MindForgerException{
            "Save: unable to find outline w/ given key (" + outlineKey + ") to save"
        };
    }
}

void Memory::remember(Outline* outline)
{
    if(config.getActiveRepository()->getType() == Repository::RepositoryType::MINDFORGER) {
        outline->setFormat(MarkdownDocument::Format::MINDFORGER);
    } else {
        outline->setFormat(MarkdownDocument::Format::MARKDOWN);
    }

    outline->checkAndFixProperties();
    rememberOutline(outline);

    if(!getOutline(outline->getKey())) {
        outlines.push_back(outline);
        outlinesMap.insert(map<string,Outline*>::value_type(outline->getKey(), outline));
        // new O was not in the index when it was saved
        semantics.invalidate();
    }
}

Outline* Memory::learnFile(const string& path)
{
    Outline* outline = mdRepresentation.outline(File(path));
    MF_DEBUG(
        endl
        << "  '" << path << "' format "
        << (outline->getFormat() == MarkdownDocument::Format::MINDFORGER ? "MF"
                                                                         : "MD"));

    // fix O type according to repository type
    switch(config.getActiveRepository()->getType()) {
    case Repository::RepositoryType::MINDFORGER:
        outline->setFormat(MarkdownDocument::Format::MINDFORGER);
        break;
    case Repository::RepositoryType::MARKDOWN:
        outline->setFormat(MarkdownDocument::Format::MARKDOWN);
        break;
    }

    if(outline->isVirgin()) {
        MF_DEBUG(endl << "    VIRGIN ~ most probably wrongly parsed > SKIPPING it");
        delete outline;
        return nullptr;
    }
    learnOutline(outline);
    return outline;
}

void Memory::learnOutline(Outline* outline)
{
    outline->setReadOnly(!persistence->isWriteable(outline->getKey()));
    bool ontologyInCave = caveRepresentation.load(outline);
    // the tag decides, but it can't be saved to plain Markdown
    if(ontologyInCave && !outline->isOntology()
       && outline->getFormat() == MarkdownDocument::Format::MARKDOWN)
    {
        outline->addTag(ontology.findOrCreateTag(Tag::KeyMindForgerOntology()));
    }
    outlines.push_back(outline);
    outlinesMap.insert(map<string,Outline*>::value_type(outline->getKey(), outline));
}

void Memory::rememberOutline(Outline* outline)
{
    // identities (N ids written to Markdown metadata) MUST be assigned before Markdown
    // is saved
    semantics.assignIdentities(outline);
    saveOutline(outline);
    // O/Ns referred to by saved claims must have the same IDs after the next start
    set<Outline*> others = semantics.takeUnsavedIdentities();
    others.erase(outline);
    for(Outline* o:others) {
        if(o->isReadOnly()) {
            // Markdown can't have IDs of Ns: frames are attached by names
            saveSemantics(o);
        } else {
            saveOutline(o);
        }
    }
}

void Memory::saveOutline(Outline* outline)
{
    // claims refer to IDs of Ns, which are in Markdown > they are saved only together
    // with it
    if(persistence->save(outline)) {
        saveSemantics(outline);
    } else {
        reportSaveError(outline->getKey());
    }
}

void Memory::saveSemantics(Outline* outline)
{
    if(!caveRepresentation.save(outline)) {
        reportSaveError(CaveOutlineRepresentation::sidecarPath(outline->getKey()));
    }
}

size_t Memory::rememberCompleteSemantics()
{
    size_t written{0};
    for(Outline* o:outlines) {
        if(caveRepresentation.save(o, semantics.getCompleteFrames(o))) {
            written++;
        } else {
            reportSaveError(CaveOutlineRepresentation::sidecarPath(o->getKey()));
        }
    }
    return written;
}

void Memory::reportSaveError(const string& path)
{
    if(saveErrorHandler) {
        saveErrorHandler(path);
    }
}

void Memory::findLostFiles()
{
    set<string> sidecars{};
    for(const string* md:repositoryIndexer.getMarkdownFiles()) {
        sidecars.insert(CaveOutlineRepresentation::sidecarPath(*md));
    }
    vector<string> lost{};
    if(config.getActiveRepository()->getMode()
       == Repository::RepositoryMode::REPOSITORY)
    {
        for(const string* path:repositoryIndexer.getAllOutlineFileNames()) {
            if(stringEndsWith(*path, CaveOutlineRepresentation::EXTENSION)
               && !sidecars.count(*path))
            {
                lost.push_back(*path);
            }
        }
    }
    sort(lost.begin(), lost.end());
    semantics.setLostFiles(lost);
}

void Memory::adoptLostFile(const string& path, Outline* outline)
{
    vector<SemanticFrame> frames = CaveOutlineRepresentation::loadFrames(path);
    CaveOutlineRepresentation::attach(outline, frames);
    rememberOutline(outline);
}

void Memory::resolveReference(
    ReferenceFinding finding, ReferenceDecision decision, const SemanticTarget& target)
{
    if(finding.problem != ReferenceFinding::Problem::LOST_FILE) {
        for(Outline* o:semantics.resolveReference(finding, decision, target))
            rememberOutline(o);
        return;
    }
    if(decision == ReferenceDecision::SEPARATE) {
        return;
    }
    if(decision == ReferenceDecision::ASSIGN) {
        // claims of O would be replaced > candidates do not have any
        if(find(finding.candidates.begin(), finding.candidates.end(), target)
           == finding.candidates.end())
        {
            return;
        }
        adoptLostFile(finding.id, target.outline);
    }
    // the file is never deleted
    string name = basenameWithoutExtension(finding.id);
    // directory w/ Markdown files has no limbo: another extension > MindForger does not
    // read it
    const bool hasLimbo = config.getActiveRepository()->getType()
        == Repository::RepositoryType::MINDFORGER;
    const string extension =
        string{CaveOutlineRepresentation::EXTENSION} + (hasLimbo ? "" : ".bak");
    if(moveFile(
           finding.id,
           persistence->createFileName(config.getLimboPath(), &name, extension)))
    {
        vector<string> lost = semantics.getLostFiles();
        lost.erase(std::remove(lost.begin(), lost.end(), finding.id), lost.end());
        semantics.setLostFiles(lost);
    }
}

void Memory::findDeletedOntology()
{
    string newest{};
    time_t newestTime{0};
    if(semantics.getOntologyState() == OntologyState::MISSING
       || semantics.getOntologyState() == OntologyState::DELETED)
    {
        for(const string& path:listFiles(config.getLimboPath())) {
            string cave = CaveOutlineRepresentation::sidecarPath(path);
            if(!stringEndsWith(path, File::EXTENSION_MD_MD) || !isFile(cave.c_str())) {
                continue;
            }
            unique_ptr<string> text{fileToString(cave)};
            string marker = string{" "} + CAVE_VERB_IS + " " + CAVE_CLASS_ONTOLOGY;
            time_t time = fileModificationTime(&path);
            if(text && text->find(marker) != string::npos && time >= newestTime) {
                newest = path;
                newestTime = time;
            }
        }
    }
    semantics.setDeletedOntology(newest);
}

Outline* Memory::restoreOntology()
{
    const string deleted = semantics.getDeletedOntology();
    if(deleted.empty()) {
        return nullptr;
    }
    // copied (not moved): whatever happens, the file in limbo is safe
    string name{Semantics::ONTOLOGY_FILE_NAME};
    string key = createOutlineKey(&name);
    copyFile(deleted, key);
    copyFile(
        CaveOutlineRepresentation::sidecarPath(deleted),
        CaveOutlineRepresentation::sidecarPath(key));
    Outline* o = isFile(key.c_str()) ? learnFile(key) : nullptr;
    if(o && !o->isOntology()) {
        o->addTag(ontology.findOrCreateTag(Tag::KeyMindForgerOntology()));
        rememberOutline(o);
    }
    semantics.invalidate();
    return o;
}

bool Memory::exportToHtml(Outline* outline, const string& fileName)
{
    return persistence->saveAsHtml(outline, fileName);
}

bool Memory::exportToMarkdown(Outline* outline, const string& fileName)
{
    return persistence->saveAsMarkdown(outline, fileName);
}

bool Memory::exportToCsv(
        const string& fileName,
        map<const Tag*,int>& tagsCardinality,
        int oheTagEncodingCardinality,
        ProgressCallbackCtx* callbackCtx)
{
    return csvRepresentation.to(
        outlines,
        tagsCardinality,
        fileName,
        oheTagEncodingCardinality,
        callbackCtx
    );
}

CsvOutlinesExport* Memory::createCsvExport(
        const string& fileName,
        const map<const Tag*,int>& tagsCardinality,
        int oheTagEncodingCardinality)
{
    return new CsvOutlinesExport{
        outlines,
        tagsCardinality,
        fileName,
        oheTagEncodingCardinality
    };
}

void Memory::forget(Outline* outline)
{
    outlinesMap.erase(outline->getKey());
    limboOutlines.push_back(outline);
    outlines.erase(std::remove(outlines.begin(), outlines.end(), outline), outlines.end());
    semantics.invalidate();
}

Memory::~Memory()
{
    for(Outline*& outline:outlines) {
        delete outline;
    }
    for(Outline*& outline:limboOutlines) {
        delete outline;
    }
    for(Stencil*& stencil:outlineStencils) {
        delete stencil;
    }
    for(Stencil*& stencil:noteStencils) {
        delete stencil;
    }
    delete persistence;
}

unsigned Memory::getOutlinesCount() const
{
    return outlines.size();
}

unsigned Memory::getOutlineMarkdownsSize() const
{
    // IMPROVE introduce dirty flag (add/remove outline and recount only then)
    unsigned int result{};
    for(Outline* outline:outlines) {
        result+=outline->getBytesize();
    }
    return result;
}

unsigned Memory::getNotesCount() const
{
    // IMPROVE PERFORMANCE cache this number & introduce dirty flag (add/remove outline and recount only then)
    unsigned int result{};
    for(Outline* outline:outlines) {
        result+=outline->getNotes().size();
    }
    return result;
}

const vector<Outline*>& Memory::getOutlines() const
{
    return outlines;
}

string Memory::createOutlineKey(const string* name)
{
    return persistence->createFileName(config.getMemoryPath(), name, File::EXTENSION_MD_MD);
}

string Memory::createLimboKey(const string* name)
{
    return persistence->createFileName(config.getLimboPath(), name, File::EXTENSION_MD_MD);
}

Outline* Memory::getOutline(const string& key) const
{
    map<string,Outline*>::const_iterator entry = outlinesMap.find(key);
    if(entry == outlinesMap.end()) {
        return nullptr;
    } else {
        return entry->second;
    }
}

std::vector<Note*>& Memory::getAllNotes(vector<Note*>& notes, bool doSortByRead, bool addNoteForOutline) const
{
    for(Outline* o:outlines) {
        if(addNoteForOutline) {
            if(mindScope) {
                if(mindScope->isInScope(o)) {
                    notes.push_back(o->getOutlineDescriptorAsNote());
                }
            } else {
                notes.push_back(o->getOutlineDescriptorAsNote());
            }
        }

        for(Note* n:o->getNotes()) {
            if(mindScope) {
                if(mindScope->isInScope(n)) {
                    notes.push_back(n);
                }
            } else {
                notes.push_back(n);
            }
        }
    }

    if(doSortByRead) {
        Outline::sortByRead(notes);
    }

    return notes;
}

const OutlineType* Memory::toOutlineType(const MarkdownAstSectionMetadata& meta)
{
    UNUSED_ARG(meta);

    return ontology.getDefaultOutlineType();
}

} // m8r namespace
