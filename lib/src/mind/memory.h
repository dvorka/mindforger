/*
 memory.h     MindForger thinking notebook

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
#ifndef M8R_MEMORY_H_
#define M8R_MEMORY_H_

#include <vector>
#include <functional>
#include <map>
#include <set>
#include <string>

#include "../debug.h"
#include "../exceptions.h"
#include "../gear/async_utils.h"
#include "../mind/ontology/ontology.h"
#include "../config/configuration.h"
#include "../repository_indexer.h"
#include "../representations/markdown/markdown_document.h"
#include "../representations/markdown/markdown_outline_representation.h"
#include "../representations/html/html_outline_representation.h"
#include "../representations/twiki/twiki_outline_representation.h"
#include "../representations/csv/csv_outline_representation.h"
#include "../representations/cave/cave_outline_representation.h"
#include "../model/outline.h"
#include "../model/note.h"
#include "../model/stencil.h"
#include "../model/tag.h"
#include "../model/resource_types.h"
#include "../persistence/persistence.h"
#include "../persistence/filesystem_persistence.h"
#include "aspect/mind_scope_aspect.h"
#include "limbo.h"
#include "semantics/semantics.h"

namespace m8r {

class Memory
{
private:
    /**
     * @brief Indicates whether Mind learned a repository.
     */
    bool aware;

    /**
     * @brief Cache outlines in memory.
     *
     * If FALSE, then outlines are always loaded from
     * filesystem on get(), else keep already loaded outline
     * ASTs in memory.
     */
    bool cache;

    RepositoryIndexer repositoryIndexer;
    Configuration& config;
    Ontology& ontology;
    MarkdownOutlineRepresentation& mdRepresentation;
    Persistence* persistence;
    TWikiOutlineRepresentation twikiRepresentation;
    CsvOutlineRepresentation csvRepresentation;
    MindScopeAspect* mindScope;
    Limbo limbo;

    std::vector<Outline*> outlines;
    std::vector<Note*> notes;
    std::vector<Stencil*> outlineStencils;
    std::vector<Stencil*> noteStencils;

    std::vector<Outline*> limboOutlines;

    // IMPROVE unordered_map
    std::map<std::string,Outline*> outlinesMap;

    // semantic memory: .cave sidecar representation and facade
    CaveOutlineRepresentation caveRepresentation;
    Semantics semantics;
    std::function<void(const std::string&)> saveErrorHandler;

public:
    explicit Memory(
        Configuration& configuration,
        Ontology& ontology,
        HtmlOutlineRepresentation& htmlRepresentation
    );
    Memory(const Memory&) = delete;
    Memory(const Memory&&) = delete;
    Memory& operator=(const Memory&) = delete;
    Memory& operator=(const Memory&&) = delete;
    virtual ~Memory();

    /**
     * @brief Set time and/or tag Mind scope.
     */
    void setMindScope(MindScopeAspect* mindScopeAspect) { mindScope = mindScopeAspect; }

    /**
     * @brief Learn repository content.
     */
    void learn();
    bool isAware() { return aware; }

    /**
     * @brief Forget everything.
     */
    void amnesia();

    std::vector<Stencil*>& getStencils(ResourceType type=ResourceType::OUTLINE);

    /**
     * @brief Create Outline from stencil, but don't learn it yet.
     */
    Outline* createOutline(Stencil* stencil);

    /**
     * @brief Learn a Notebook tree.
     */
    Outline* learnNotebookTree(const std::string& fileNamePath);

    /**
     * @brief Convert TWiki file to MD file (O not instantiated).
     */
    bool learnOutlineTWiki(const std::string& twikiFileName, const std::string& outlineFileName);

    /**
     * @brief Create Note from stencil, but don't learn it yet.
     */
    Note* createNote(Stencil* stencil);

    /**
     * @brief Verify whether Outline can be remembered (written).
     */
    bool canRemember(const std::string& outlineKey);

    /**
     * @brief Set the function which tells the user that the file (its path is given)
     * was not saved.
     */
    void setSaveErrorHandler(const std::function<void(const std::string&)>& handler) {
        saveErrorHandler = handler;
    }
    /**
     * @brief .cave files which exist, but can't be read: they are never overwritten.
     */
    const std::set<std::string>& getUnreadableSemantics() const {
        return caveRepresentation.getUnreadable();
    }

    /**
     * @brief Remember known Outline by saving it.
     */
    void remember(const std::string& outlineKey);

    /**
     * @brief Remember new Outline.
     */
    void remember(Outline* outline);

    /**
     * @brief Write .cave files of all Os including generated claims, which other
     * applications (e.g. AI agents) can't generate.
     *
     * Markdown files are not changed. Generated claims are ignored on read, and they
     * are gone from the file when its O is saved.
     *
     * @return number of written files, the others are reported as save errors.
     */
    size_t rememberCompleteSemantics();

    /**
     * @brief Export Outline to HTML.
     * @return `true` on success.
     */
    bool exportToHtml(Outline* outline, const std::string& fileName);

    /**
     * @brief Export Outline to Markdown.
     * @return `true` on success.
     */
    bool exportToMarkdown(Outline* outline, const std::string& fileName);

    /**
     * @brief Export memory to CSV (blocking).
     * @return `true` on success.
     */
    bool exportToCsv(
        const std::string& fileName,
        std::map<const Tag*,int>& tagsCardinality,
        int oheTagEncodingCardinality,
        ProgressCallbackCtx* callbackCtx = nullptr
    );

    /**
     * @brief Create incremental export of memory to CSV.
     *
     * Use it to export memory step by step e.g. from UI event loop
     * with progress and cancellation. Caller owns the returned instance.
     */
    CsvOutlinesExport* createCsvExport(
        const std::string& fileName,
        const std::map<const Tag*,int>& tagsCardinality,
        int oheTagEncodingCardinality
    );

    /**
     * @brief Forget Outline.
     */
    void forget(Outline* outline);

    /**
     * @brief Get Ontology.
     * @return Ontology
     */
    Ontology& getOntology() { return ontology; }
    Semantics& getSemantics() { return semantics; }
    /**
     * @brief Look for a deleted Ontology O in limbo (the last deleted one) - unless
     * there is one in the memory.
     */
    void findDeletedOntology();
    /**
     * @brief Apply user's decision about references and save changed Os - see
     * Semantics::checkReferences().
     */
    void resolveReference(
        ReferenceFinding finding,
        ReferenceDecision decision,
        const SemanticTarget& target);
    /**
     * @brief Copy the deleted Ontology O from limbo back to the memory, nullptr if it
     * can't be done.
     */
    Outline* restoreOntology();

    /**
     * @brief Get the number of Outlines.
     */
    unsigned getOutlinesCount() const;

    /**
     * @brief Get the size of outline MDs in bytes.
     */
    unsigned int getOutlineMarkdownsSize() const;

    /**
     * @brief Get the number of notes of all Outlines.
     */
    unsigned getNotesCount() const;

    std::string createOutlineKey(const std::string* name);
    std::string createLimboKey(const std::string* name);

    /**
     * @brief Get list of outlines.
     *
     * Get list of outlines - name/description/metadata presence
     * is guaranteed, while AST is not.
     */
    const std::vector<Outline*>& getOutlines() const;

    /**
     * @brief Get full outline.
     *
     * Get outline including AST - if Outline contains only name/description/metadata,
     * then AST is loaded and full outline returned.
     */
    Outline* getOutline(const std::string &key) const;

    /**
     * @brief Get Ns of all outlines.
     *
     * @param sortByRead        sort Ns using read timestamp
     * @param addNoteForOutline add also N for every O
     */
    std::vector<Note*>& getAllNotes(std::vector<Note*>& notes, bool sortByRead=false, bool addNoteForOutline=false) const;

    /*
     * UTILS
     */

    RepositoryIndexer& getRepositoryIndexer() { return repositoryIndexer; }
    Persistence& getPersistence() const { return *persistence; }

private:
    const OutlineType* toOutlineType(const MarkdownAstSectionMetadata&);
    /**
     * @brief Load O from the file, nullptr if there is nothing to load.
     */
    Outline* learnFile(const std::string& path);
    /**
     * @brief Load O semantics from its .cave sidecar and register the O.
     */
    void learnOutline(Outline* outline);
    void rememberOutline(Outline* outline);
    void saveOutline(Outline* outline);
    void saveSemantics(Outline* outline);
    void reportSaveError(const std::string& path);
    /**
     * @brief Look for .cave files whose Markdown file is gone (renamed or deleted by
     * other application).
     */
    void findLostFiles();
    void adoptLostFile(const std::string& path, Outline* outline);

};

} /* namespace */

#endif /* M8R_MEMORY_H_ */
