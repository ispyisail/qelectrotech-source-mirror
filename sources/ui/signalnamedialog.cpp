/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 2 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "signalnamedialog.h"

#include "../diagram.h"
#include "../qetgraphicsitem/element.h"
#include "../qetinformation.h"
#include "../qetproject.h"
#include "../undocommand/changeelementinformationcommand.h"
#include "../utils/qetsettings.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPointer>

#include <algorithm>

namespace
{
	QString nameOf(const Element *report)
	{
		return report->elementInformations()
				.value(QETInformation::ELMT_LABEL).toString().trimmed();
	}
}

/**
	@brief SignalNameDialog::SignalNameDialog
	@param report : the folio report just placed. One which comes from
	another folio is proposed the first name waiting for it
	@param parent : parent widget
	@param used : names which wait no longer
*/
SignalNameDialog::SignalNameDialog(Element *report, QWidget *parent,
								   const QStringList &used) :
	QDialog(parent)
{
	setWindowTitle(tr("Signal name"));
	auto *layout = new QFormLayout(this);
	m_name = new QComboBox(this);
	m_name->setObjectName(QStringLiteral("signalName"));
	m_name->setEditable(true);
		//Or L1 typed becomes the L10 of the list
	m_name->setCompleter(nullptr);
	m_name->setMinimumContentsLength(20);
	m_name->setToolTip(tr("Two folio reports of the same name are linked. The "
						  "list holds the names which still lack their other "
						  "end."));
	QStringList names = waitingNames(report);
	for (const QString &name : used) names.removeAll(name);
	m_name->addItems(names);
	const QString own = nameOf(report);
	if (!own.isEmpty())
		m_name->setEditText(own);
	else if (report->linkType() != Element::PreviousReport)
		m_name->setEditText(QString());
	layout->addRow(tr("Signal name"), m_name);

	auto *buttons = new QDialogButtonBox(
				QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	layout->addRow(buttons);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	m_name->setFocus();
	m_name->lineEdit()->selectAll();
}

QString SignalNameDialog::name() const
{
	return m_name->currentText().trimmed();
}

/**
	@return true if the setting is on, and the project of @p symbol, a
	folio report, chains its reports by their label: the name is of no
	use to the links of another project
*/
bool SignalNameDialog::asksFor(Element *symbol)
{
	if (!symbol || !(symbol->linkType() & Element::AllReport)
		|| !QetSettings::askSignalNamePlacingReport())
		return false;
	const QETProject *project = symbol->diagram()
			? symbol->diagram()->project() : nullptr;
	return project && project->chainedReports()
			&& project->chainedReportsKey() == QETProject::ReportLinkKey::Label;
}

QStringList SignalNameDialog::waitingNames(Element *report)
{
	QStringList names;
	if (!report || !report->diagram() || !report->diagram()->project())
		return names;
	const Element::kind other = report->linkType() == Element::NextReport
			? Element::PreviousReport : Element::NextReport;
	const QList<Diagram *> folios = report->diagram()->project()->diagrams();
	for (const Diagram *folio : folios) {
		if (folio == report->diagram()) continue;
		QList<Element *> waiting;
		for (Element *element : folio->elements())
			if (element->linkType() == other && element->isFree()
				&& !nameOf(element).isEmpty())
				waiting << element;
			//As they are read on the folio: down, then to the right
		std::sort(waiting.begin(), waiting.end(), [](Element *a, Element *b) {
			return a->y() != b->y() ? a->y() < b->y() : a->x() < b->x();
		});
		for (const Element *element : std::as_const(waiting))
			if (!names.contains(nameOf(element))) names << nameOf(element);
	}
	return names;
}

bool SignalNameDialog::give(Element *report, const QString &name)
{
	if (!report || !report->diagram() || name.trimmed().isEmpty()
		|| name.trimmed() == nameOf(report))
		return false;
	const DiagramContext old_info = report->elementInformations();
	DiagramContext new_info = old_info;
	new_info.addValue(QETInformation::ELMT_LABEL, name.trimmed());
		//A name typed no longer follows a numbering's formula
	new_info.remove(QETInformation::ELMT_FORMULA);
	new_info.remove(QETInformation::ELMT_FORMULA_ID);
	auto *undo = new ChangeElementInformationCommand(report, old_info, new_info);
	undo->setText(QObject::tr("Set the signal name"));
	report->diagram()->undoStack().push(undo);
	return true;
}

/**
	Ask the name of @p report and give it. Cancel leaves the report as it
	was placed.
*/
bool SignalNameDialog::askFor(Element *report, QWidget *parent, QStringList *used)
{
	if (!report || !report->diagram()) return true;
	QPointer<Element> placed = report;
	SignalNameDialog dialog(report, parent, used ? *used : QStringList());
	if (dialog.exec() != QDialog::Accepted) return false;
	if (placed) give(placed, dialog.name());
	if (used) *used << dialog.name();
	return true;
}
