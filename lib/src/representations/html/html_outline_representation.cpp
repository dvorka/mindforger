/*
 html_outline_representation.cpp     MindForger thinking notebook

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
#include "html_outline_representation.h"

namespace m8r {

using namespace std;

HtmlOutlineRepresentation::HtmlOutlineRepresentation(
        Ontology& ontology,
        RepresentationInterceptor* descriptionInterceptor)
    : config(Configuration::getInstance()),
      exportColors{},
      lf{exportColors},
      markdownRepresentation(ontology, descriptionInterceptor)
{
#if defined MF_MD_2_HTML_CMARK
    markdownTranscoder = new CmarkGfmMarkdownTranscoder{};
#else
    markdownTranscoder = nullptr;
#endif
}

HtmlOutlineRepresentation::~HtmlOutlineRepresentation()
{
    if(markdownTranscoder) {
        delete markdownTranscoder;
    }
}

HtmlOutlineRepresentation::HtmlOutlineRepresentation(
        Ontology& ontology,
        HtmlColorsRepresentation& lf,
        RepresentationInterceptor* descriptionInterceptor)
    : HtmlOutlineRepresentation{ontology, descriptionInterceptor}
{
    this->lf = lf;
}

void HtmlOutlineRepresentation::fgBgTextColorStyle(string& html)
{
    html += "color: ";
    html += lf.getHtmlTextColor();
    html += "; background-color: ";
    html += lf.getHtmlBackgroundColor();
    html += ";";
}

void HtmlOutlineRepresentation::outlineTypeToHtml(const OutlineType* outlineType, string& html)
{
    if(outlineType) {
        html += "<span style='color: ";
        html += outlineType->getColor().asHtml();
        html += "; font-style: italic;'> ";
        html += outlineType->getName();
        html += " </span>";
    }
}

void HtmlOutlineRepresentation::noteTypeToHtml(
    const NoteType* noteType, string& html
) {
    if(noteType) {
        html += "&nbsp;&nbsp;<span style='color: ";
        html += noteType->getColor().asHtml();
        html += "; font-style: italic;'> ";
        html += noteType->getName();

        // TODO parent-child relationship rendering
        html += " ";
        html += "&#9670;"; // composition
        //html += "&#9671;"; // aggregation
        //html += "&#9651;"; // isa

        html += " </span>";
    }
}

void HtmlOutlineRepresentation::organizerTypeToHtml(
    const Organizer* organizer, string& html
) {
    html += "&nbsp;&nbsp;<span style='color: ";
    html += Color::RED().asHtml();
    html += "; font-style: italic;'> ";
    html += organizer->getOrganizerTypeAsStr();
    html += " ";
    html += "&#9670;"; // composition
    html += " </span>";
}

void HtmlOutlineRepresentation::tagsToHtml(const vector<const Tag*>* tags, string& html)
{
    //text += "&nbsp;&nbsp;<table cellspacing='0' border='0' style='color: #ffffff; background-color: #00cc00; font-weight: normal;'><tr><td>urgent</td></tr></table>";
    if(!tags->empty()) {
        for(const Tag* t:*tags) {
            if(!stringistring(string("none"), t->getName())) {
                html += "&nbsp;&nbsp;<span style='color: #ffffff; background-color: ";
                html += t->getColor().asHtml();
                html += "; font-weight: normal;'> ";
                html += t->getName();
                html += "&nbsp;</span>";
            }
        }
    }
}

void HtmlOutlineRepresentation::factsToHtml(const SemanticFrame& frame, string& html)
{
    auto escape = [](const string& s) {
        string e{};
        for(char c:s) {
            switch(c) {
            case '<': e += "&lt;"; break;
            case '>': e += "&gt;"; break;
            case '&': e += "&amp;"; break;
            case '\'': e += "&#39;"; break;
            default: e += c;
            }
        }
        return e;
    };

    // definition (Ontology N) shows all its attributes - they are its look
    size_t max = frame.isDefinition() ? frame.claims.size() : MAX_FACT_LINE_ATTRIBUTES;
    size_t count{0};
    for(const CaveClaim& c:frame.claims) {
        if(!c.isAttribute() || count >= max) continue;
        html +=
            count++ ? " &middot; " : "<div style='font-size: smaller; opacity: 0.75;'>";
        html += "<b>" + escape(c.key) + "</b>: " + escape(c.value);
        if(c.value.size() == 7 && c.value[0] == '#'
           && c.value.find_first_not_of("0123456789abcdefABCDEF", 1) == string::npos)
        {
            html += " <span style='background-color: " + c.value
                + ";'>&nbsp;&nbsp;&nbsp;</span>";
        }
    }
    if(count) {
        html += "</div>";
    }
}

void HtmlOutlineRepresentation::outlineMetadataToHtml(const Outline* outline, string& html)
{
    if(outline) {
        html += "<span style='color: ";
        html += outline->getType()->getColor().asHtml();
        html += "; font-style: italic;' title='Last read on ";
        html += datetimeToString(outline->getRead());
        html += ", last write on ";
        html += datetimeToString(outline->getModified());
        html += "'> with ";
        html += std::to_string(outline->getReads());
        html += " reads and ";
        html += std::to_string(outline->getRevision());
        html += " writes</span>";
    }
}

void HtmlOutlineRepresentation::header(string& html, string* basePath, bool standalone, int yScrollTo)
{
    if(!config.isUiHtmlTheme()) {
        // RAW THEME
        html.assign(
            "<!DOCTYPE html>\n"
            "<html>"
            "<head><meta charset=\"UTF-8\"></head>"
            "<body style='");
        fgBgTextColorStyle(html);
        html += "'><pre>";
    } else {
        // LIGHT/DARK HTML THEME
        html.assign(
            "<!DOCTYPE html>\n"
            "<html>"
            "<head>"
            "<meta charset=\"UTF-8\">"
        );
#ifdef DO_MF_DEBUG
        html += "\n";
#endif

        // RELATIVE URLS: html@base to ensure relative links/images resolution
        if(basePath) {
            html += "<base href=\"file://";
            html += *basePath;
            html += "/\">";
#ifdef DO_MF_DEBUG
        html += "\n";
#endif
        }

        // TODO SCROLLING: scrolling bridge
        //html += "<script type=\"text/javascript\">window.onscroll = function() { synchronizer.webViewScrolled(); };</script>";
#ifdef DO_MF_DEBUG
        //html += "\n";
#endif

        // DIAGRAMS: mermaid.js 12.x
        // - download from: https://cdn.jsdelivr.net/npm/mermaid@12.2.0/dist/mermaid.min.js
        // - offline bundle is lowered for Qt WebEngine 5.15 (Chromium 83/87) using
        //   esbuild --target=chrome83 and prefixed with polyfills (Array.at, structuredClone, ...)
        // - live demo: https://mermaid.live
        // NOTE: interactive rendering is offline-only (no CDN option) - standalone HTML
        // export still uses the CDN since qrc:/ resources are not available outside the app
        if(standalone) {
            html += "<script type=\"text/javascript\" src=\"";
            html += JS_LIB_MERMAILD_URL;
            html += "\"></script>";
        } else {
            switch(config.getUiEnableDiagramsInMd()) {
            case Configuration::JavaScriptLibSupport::OFFLINE:
                html += "<script type=\"text/javascript\" src=\"qrc:/js/mermaid.js\"></script>";
#ifdef DO_MF_DEBUG
                html += "\n";
#endif
                // diagram theme must match the HTML theme (mermaid renders on page load)
                html += "<script type=\"text/javascript\">mermaid.initialize({startOnLoad:true,theme:'";
                html += string{config.getUiHtmlCssPath()} == UI_HTML_THEME_CSS_DARK ? "dark" : "default";
                html += "'});</script>";
#ifdef DO_MF_DEBUG
                html += "\n";
#endif
                break;
            default:
                break;
            }
        }

        // MATH: KaTeX (fast, offline) or MathJax (legacy, offline)
        // - KaTeX doc: https://katex.org/docs/browser.html
        // - MathJax doc: https://docs.mathjax.org/en/latest/start.html
        // NOTE:
        // - only $...$/$$...$$ delimiters are supported
        //   (other delimiters would NOT survive CommonMark rendering)
        static const char* MATH_DELIMITERS_KATEX =
            "document.addEventListener('DOMContentLoaded',function(){"
            "renderMathInElement(document.body,{delimiters:["
            "{left:'$$',right:'$$',display:true},"
            "{left:'$',right:'$',display:false}"
            "]});});";
        if(standalone) {
            // standalone HTML export: qrc:/ resources are not available outside the app
            html += "<link rel=\"stylesheet\" href=\"";
            html += JS_LIB_KATEX_CSS_URL;
            html += "\">";
            html += "<script src=\"";
            html += JS_LIB_KATEX_JS_URL;
            html += "\"></script>";
            html += "<script src=\"";
            html += JS_LIB_KATEX_AUTORENDER_URL;
            html += "\"></script>";
            html += "<script>";
            html += MATH_DELIMITERS_KATEX;
            html += "</script>";
        } else {
            switch(config.getUiEnableMathInMd()) {
            case Configuration::MathJsLibSupport::MATH_KATEX:
                html += "<link rel=\"stylesheet\" href=\"qrc:/html-css/katex.min.css\">";
#ifdef DO_MF_DEBUG
                html += "\n";
#endif
                html += "<script type=\"text/javascript\" src=\"qrc:/js/katex.min.js\"></script>";
#ifdef DO_MF_DEBUG
                html += "\n";
#endif
                html += "<script type=\"text/javascript\" src=\"qrc:/js/katex-auto-render.min.js\"></script>";
#ifdef DO_MF_DEBUG
                html += "\n";
#endif
                html += "<script type=\"text/javascript\">";
                html += MATH_DELIMITERS_KATEX;
                html += "</script>";
#ifdef DO_MF_DEBUG
                html += "\n";
#endif
                break;
            case Configuration::MathJsLibSupport::MATH_MATHJAX:
                // same $...$/$$...$$-only rationale as MATH_DELIMITERS_KATEX above
                html += "<script type=\"text/javascript\">window.MathJax = {tex: {inlineMath: [['$','$']]}};</script>";
#ifdef DO_MF_DEBUG
                html += "\n";
#endif
                html += "<script type=\"text/javascript\" src=\"qrc:/js/mathjax-tex-svg.js\"></script>";
#ifdef DO_MF_DEBUG
                html += "\n";
#endif
                break;
            default:
                break;
            }
        }

        // SYNTAX HIGHLIGHTING: highlight.js 11.x - offline qrc:/ bundle in-app,
        // standalone HTML export uses a CDN (qrc:/ resources are not available outside the app)
        if(standalone) {
            html += "<link rel=\"stylesheet\" href=\"";
            html += JS_LIB_HLJS_CSS_URL;
            html += "\">";
            html += "<script src=\"";
            html += JS_LIB_HLJS_JS_URL;
            html += "\"></script>";
            html += "<script>hljs.highlightAll();</script>";
        } else if(config.isUiEnableSrcHighlightInMd() && config.isHtmlRenderingWebEngineBackend()) {
            html += "<link rel=\"stylesheet\" href=\"qrc:/html-css/highlight.css\"/>";
#ifdef DO_MF_DEBUG
            html += "\n";
#endif
            html += "<script type=\"text/javascript\" src=\"qrc:/js/highlight.js\"></script>";
#ifdef DO_MF_DEBUG
            html += "\n";
#endif
            html += "<script type=\"text/javascript\">hljs.highlightAll();</script>";
#ifdef DO_MF_DEBUG
            html += "\n";
#endif
        }

        // UI THEME CSS:
        html += "<link rel=\"stylesheet\" href=\"";
        if(standalone) {
            html += EXPORT_DEFAULT_CSS_URL;
        } else {
            html += config.getUiHtmlCssPath();
        }
        html += "\"/>";
#ifdef DO_MF_DEBUG
        html += "\n";
#endif

        if(yScrollTo > 0) {
            html += "<script type=\"text/javascript\">window.addEventListener('load', function () { window.scrollTo(0, (document.body.scrollHeight/100) * ";
            html += std::to_string(yScrollTo);
            html += "); });</script>";
        }

        html +=
            "</head>"
            "<body>";
    }
}

void HtmlOutlineRepresentation::footer(string& html)
{
    if(!config.isUiHtmlTheme()) {
        html += "</pre>";
    }
    html +=
        "</body>"
        "</html>";
}

string* HtmlOutlineRepresentation::to(const string* markdown, string* html, string* basePath, bool standalone, int yScrollTo)
{
    if(!config.isUiHtmlTheme()) {
        header(*html, basePath, standalone, yScrollTo);
        html->append(*markdown);
        footer(*html);
    } else {
        html->clear();
        header(*html, basePath, standalone, yScrollTo);

        if(markdown->size() > 0) {
#ifdef MF_NO_MD_2_HTML
            html->append("<pre>");
            html->append(*markdown);
            html->append("</pre>");
#else
            markdownTranscoder->to(RepresentationType::HTML, markdown, html);
#endif
        }

        footer(*html);
    }

#ifdef MF_DEBUG_HTML
    // debug generated HTML
    MF_DEBUG("=== BEGIN HTML ===" << endl << *html << endl << "=== END HTML ===" << endl);
#endif
    return html;
}

string* HtmlOutlineRepresentation::toNoMeta(Outline* outline, string* html, bool standalone, int yScrollTo)
{
    // IMPROVE markdown can be processed by Mind to be enriched with various links and relationships
    string* markdown = markdownRepresentation.to(outline);
    to(markdown, html, nullptr, standalone, yScrollTo);
    delete markdown;
    return html;
}

string* HtmlOutlineRepresentation::to(
        Outline* outline,
        std::string* html,
        bool standalone,
        bool autolinking,
        bool whole,
        bool metadata,
        int yScrollTo)
{
    if(!metadata) {
        return toNoMeta(outline, html, standalone, yScrollTo);
    }

    if(!config.isUiHtmlTheme()) {
        header(*html, nullptr, standalone, 0);
        string markdown{"# "};
        markdown += outline->getName();
        markdown += "\n";
        markdown += outline->getOutlineDescriptorAsNote()->getDescriptionAsString();
        html->append(markdown);
        footer(*html);
    } else {
        string htmlHeader{};
        htmlHeader.reserve(1000);

        // table
        htmlHeader =
                "<body>" // body tag is later replaced in generated HTML > must be present in the header
                "<table style='width: 100%; border-collapse: collapse; border: none;'>"
                "<tr style='border-collapse: collapse; border: none;'>"
                "<td style='border-collapse: collapse; border: none;'>"
                "<h2>";
        htmlHeader += outline->getName();
        htmlHeader += "</h2>";

        // O type
        outlineTypeToHtml(outline->getType(), htmlHeader);

        // tags, reads/writes and timestamps
        // IMPROVE show rs/ws/... only if it's MF repository (hide it otherwise) + configuration allows to hide it in all cases
        outlineMetadataToHtml(outline, htmlHeader);
        htmlHeader +=
                "</td>"
                "<td style='width: 50px; border-collapse: collapse; border: none;'>";
        if(outline->getProgress()) {
            htmlHeader += "<h1>";
            htmlHeader += std::to_string(outline->getProgress());
            htmlHeader += "%&nbsp;&nbsp;</h1>";
        }
        htmlHeader +=
                "</td>"
                "<td style='width: 50px; border-collapse: collapse; border: none;'>"
                "<table style='font-size: 100%; border-collapse: collapse; border: none;'>"
                "<tr style='border-collapse: collapse; border: none;'>";
        if(outline->getImportance() || outline->getUrgency()) {
            if(outline->getImportance() > 0) {
                for(int i=0; i<=4; i++) {
                    htmlHeader += "<td style='border-collapse: collapse; border: none;'>";
                    if(outline->getImportance()>i) {
                        htmlHeader += "&#"+std::to_string(U_CODE_IMPORTANCE_ON)+";";
                    } else {
                        htmlHeader += "&#"+std::to_string(U_CODE_IMPORTANCE_OFF)+";";
                    }
                    htmlHeader += "</td>";
                }
            } else {
                for(int i=0; i<5; i++) {
                    htmlHeader +=
                            "<td style='border-collapse: collapse; border: none;'>"
                            "&#"+std::to_string(U_CODE_IMPORTANCE_OFF)+";"
                            "</td>";
                }
            }
            htmlHeader +=
                    "</tr>"
                    "<tr style='border-collapse: collapse; border: none;'>";
            if(outline->getUrgency()>0) {
                for(int i=0; i<=4; i++) {
                    if(outline->getUrgency()>i) {
                        htmlHeader +=
                                "<td style='border-collapse: collapse; border: none;'>"
                                "&#"+std::to_string(U_CODE_URGENCY_ON)+";"
                                "</td>";
                    } else {
                        htmlHeader +=
                                "<td style='border-collapse: collapse; border: none;'>"
                                "&#"+std::to_string(U_CODE_URGENCY_OFF)+";"
                                "</td>";
                    }
                }
            } else {
                for(int i=0; i<5; i++) {
                    htmlHeader +=
                            "<td style='border-collapse: collapse; border: none;'>"
                            "&#"+std::to_string(U_CODE_URGENCY_OFF)+";"
                            "</td>";
                }
            }
        }
        htmlHeader +=
                "</tr></table>"
                "</td>"
                "</tr></table>";

        // O tags
        tagsToHtml(outline->getTags(), htmlHeader);
        htmlHeader += "<br/>";
        if(config.isUiSemanticFactLine() || outline->getSemantics().isDefinition()) {
            factsToHtml(outline->getSemantics(), htmlHeader);
        }

        // HTML completion
        string outlineMd{};
        string path, file;
        pathToDirectoryAndFile(outline->getKey(), path, file);

        // O header
        if(autolinking) {
            markdownRepresentation.toDescription(
                outline->getOutlineDescriptorAsNote(),
                &outlineMd,
                autolinking
            );
        } else {
            outlineMd.append(
                outline->getOutlineDescriptorAsNote()->getDescriptionAsString()
            );
        }
        // Ns
        if(whole) {
            const vector<Note*>& notes=outline->getNotes();
            if(notes.size()) {
                string noteMd{};
                for(Note* note:notes) {
                    outlineMd.append("\n");
                    // TODO MD representation to render also tags as HTML injected code (under section)
                    markdownRepresentation.to(
                        note,
                        &noteMd,
                        outline->getFormat()==MarkdownDocument::Format::MINDFORGER,
                        autolinking
                    );
                    outlineMd.append(noteMd);
                    noteMd.clear();
                }
            }
        }

        // MD 2 HTML
        to(&outlineMd, html, &path, false, yScrollTo);
        // inject custom HTML header
        html->replace(
                    html->find("<body>"), // <body> element index
                    6, // <body> element length (chars to be replaced)
                    htmlHeader); // new string
    }

#ifdef MF_DEBUG_HTML
    // debug MD
    MF_DEBUG("=== BEGIN HEADER MD ===" << endl << *html << endl << "=== END HEADER MD ===" << endl);
    // debug generated HTML
    MF_DEBUG("=== BEGIN HEADER HTML ===" << endl << *html << endl << "=== END HEADER HTML ===" << endl);
#endif

    return html;
}

string* HtmlOutlineRepresentation::to(
    const Note* note,
    string* html,
    bool autolinking,
    int yScrollTo)
{
    string* markdown = new string{};
    markdown->reserve(MarkdownOutlineRepresentation::AVG_NOTE_SIZE);
    markdownRepresentation.to(note, markdown, true, autolinking);

    string path, file;
    pathToDirectoryAndFile(note->getOutlineKey(), path, file);
    to(markdown, html, &path, false, yScrollTo);
    delete markdown;

    // N tags (aligned with O header rendering) and attributes: under N title
    string underTitleHtml{};
    if(config.isUiHtmlTheme()) {
        tagsToHtml(note->getTags(), underTitleHtml);
        if(!underTitleHtml.empty()) {
            underTitleHtml.insert(0, "<div>");
            underTitleHtml += "</div>";
        }
    }
    if(config.isUiSemanticFactLine() || note->getSemantics().isDefinition()) {
        factsToHtml(note->getSemantics(), underTitleHtml);
    }
    if(!underTitleHtml.empty()) {
        html->insert(findNoteTitleEnd(*html), underTitleHtml);
    }

    return html;
}

size_t HtmlOutlineRepresentation::findNoteTitleEnd(const string& html)
{
    static const string BODY{"<body>"};
    static const string WHITESPACE{" \t\r\n"};

    size_t bodyIdx = html.find(BODY);
    if(bodyIdx == string::npos) {
        return html.size();
    }
    bodyIdx += BODY.size();

    // only <h1> ... <h6> at the start of the body is N title - too deep N title
    // is a paragraph and a heading in N description must not be mistaken for it
    const size_t titleIdx = html.find_first_not_of(WHITESPACE, bodyIdx);
    if(titleIdx != string::npos
       && titleIdx+3 < html.size()
       && html.compare(titleIdx, 2, "<h") == 0
       && html[titleIdx+2] >= '1' && html[titleIdx+2] <= '6'
       && (html[titleIdx+3] == '>' || WHITESPACE.find(html[titleIdx+3]) != string::npos)
    ) {
        const string headingEnd{string{"</h"} + html[titleIdx+2] + ">"};
        const size_t idx = html.find(headingEnd, titleIdx);
        if(idx != string::npos) {
            return idx + headingEnd.size();
        }
    }

    // no title heading (e.g. too deep N) > tags at the beginning of the body
    return bodyIdx;
}

} // m8r namespace
