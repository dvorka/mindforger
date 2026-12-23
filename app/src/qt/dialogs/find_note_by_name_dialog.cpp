/*
 find_note_by_name_dialog.cpp     MindForger thinking notebook

 Copyright (C) 2016-2026 Martin Dvorak <martin.dvorak@mindforger.com>

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program. If not, see <http://www.gnu.org/licenses/>.
*/
#include "find_note_by_name_dialog.h"

namespace m8r {

using namespace std;

FindNoteByNameDialog::FindNoteByNameDialog(QWidget *parent)
    : FindOutlineByNameDialog(parent),
      scope{nullptr}
{
    // widgets
    label->setText(tr("Note &name:"));
    findButton->setText(tr("&Open Note"));

    // Pointer Notes are hidden by default: the Note which describes the thing is searched
    pointersCheckBox = new QCheckBox{tr("inc&lude >>>"), this};
    pointersCheckBox->setToolTip(tr("Pointer Notes (X >>>) - X is described elsewhere"));
    pointersCheckBox->setVisible(false);
    QBoxLayout* boxLayout = static_cast<QBoxLayout*>(layout());
    boxLayout->insertWidget(boxLayout->indexOf(scopeCheckBox)+1, pointersCheckBox);
    setTabOrder(scopeCheckBox, pointersCheckBox);
    QObject::connect(pointersCheckBox, SIGNAL(toggled(bool)), this, SLOT(slotIncludePointers()));

    // dialog
    setWindowTitle(tr("Find Note by Name"));
}

FindNoteByNameDialog::~FindNoteByNameDialog()
{
}

void FindNoteByNameDialog::show(const vector<Note*>& notes, const vector<Outline*>& outlines)
{
    this->notes = notes;
    this->outlines = outlines;
    pointersCheckBox->setVisible(true);
    if(!outlines.empty()) {
        label->setText(tr("Notebook or Note &name:"));
    }
    showThings(true);
}

void FindNoteByNameDialog::slotIncludePointers()
{
    showThings(false);
}

void FindNoteByNameDialog::showThings(bool init)
{
    // use parent dialog to handle names + keep shadow vector of (filtered) Notes in here for choice
    // IMPROVE performance - consider pointer instead of string copy
    vector<Thing*> things{};
    vector<string> names{};
    for(Outline* o:outlines) {
        things.push_back(o);
        names.push_back(o->getName() + " (" + tr("Notebook").toStdString() + ")");
    }
    for(Note* n:notes) {
        if(n->isPointer() && !pointersCheckBox->isChecked()) {
            continue;
        }
        things.push_back(n);
        // IMPROVE make this Note's method: getScopedName()
        names.push_back(
            scope ? n->getName() : n->getName() + " (" + n->getOutline()->getName() + ")");
    }

    FindOutlineByNameDialog::show(things, &names, scope!=nullptr, init);
}

} // m8r namespace
