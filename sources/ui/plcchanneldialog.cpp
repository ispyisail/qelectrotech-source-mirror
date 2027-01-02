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
// SPDX-License-Identifier: GPL-2.0-or-later
#include "plcchanneldialog.h"

#include "../diagram.h"
#include "../elementdialog.h"
#include "../plc/plcchannelplacement.h"
#include "../properties/elementdata.h"
#include "../qetgraphicsitem/element.h"
#include "../qetproject.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

PlcChannelDialog::PlcChannelDialog(QETProject *project, QWidget *parent) :
	QDialog(parent),
	m_project(project)
{
	setWindowTitle(tr("Place a PLC channel"));
	auto *layout = new QVBoxLayout(this);
	auto *intro = new QLabel(
			tr("Pick a free entry of a PLC card. Its channel symbol then "
			   "follows the mouse on the folio shown: click where it goes, "
			   "and it is linked to the entry."), this);
	intro->setWordWrap(true);
	layout->addWidget(intro);

	m_tree = new QTreeWidget(this);
	m_tree->setObjectName(QStringLiteral("plcEntries"));
	m_tree->setHeaderLabels({tr("Entry"), tr("Type"), tr("Address"),
							 tr("Function")});
	m_tree->setRootIsDecorated(true);
	m_tree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
	layout->addWidget(m_tree, 1);

	auto *symbol_row = new QHBoxLayout();
	symbol_row->addWidget(new QLabel(tr("Channel symbol:"), this));
	m_symbol = new QLabel(this);
	m_symbol->setObjectName(QStringLiteral("plcChannelSymbol"));
	symbol_row->addWidget(m_symbol, 1);
	m_choose = new QPushButton(tr("Choose..."), this);
	m_choose->setObjectName(QStringLiteral("plcChooseSymbol"));
	symbol_row->addWidget(m_choose);
	layout->addLayout(symbol_row);

	m_go_on = new QCheckBox(
			tr("Then place the next free entry of the card"), this);
	m_go_on->setObjectName(QStringLiteral("plcGoOn"));
	m_go_on->setChecked(true);
	layout->addWidget(m_go_on);

	m_message = new QLabel(this);
	m_message->setWordWrap(true);
	layout->addWidget(m_message);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	m_place = buttons->addButton(tr("Place"), QDialogButtonBox::AcceptRole);
	m_place->setObjectName(QStringLiteral("plcPlace"));
	m_place->setDefault(true);
	layout->addWidget(buttons);

	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(m_place, &QPushButton::clicked, this, &PlcChannelDialog::place);
	connect(m_choose, &QPushButton::clicked,
			this, &PlcChannelDialog::chooseSymbol);
	connect(m_tree, &QTreeWidget::currentItemChanged,
			this, &PlcChannelDialog::currentChanged);
	connect(m_tree, &QTreeWidget::itemDoubleClicked,
			this, [this](QTreeWidgetItem *item) {
		if (m_entries.contains(item)) place();
	});

	resize(560, 420);
	fill();
}

Element *PlcChannelDialog::card() const { return m_card.data(); }
int PlcChannelDialog::entry() const { return m_entry; }
QHash<int, ElementsLocation> PlcChannelDialog::symbols() const
{
	return m_symbols;
}
QHash<int, ElementsLocation> PlcChannelDialog::entrySymbols() const
{
	return m_entry_symbols;
}
bool PlcChannelDialog::goOn() const { return m_go_on->isChecked(); }

void PlcChannelDialog::fill()
{
	m_tree->clear();
	m_entries.clear();
	const auto cards = PlcChannelPlacement::cardsWithFreeEntries(m_project);
	QTreeWidgetItem *first = nullptr;
	for (const auto &[card, free] : cards) {
		const QString label = card->actualLabel().trimmed();
		const int folio = m_project->folioIndex(card->diagram()) + 1;
		auto *top = new QTreeWidgetItem(m_tree);
		//: %1 is the card's label, or its name; %2 the folio it is on
		top->setText(0, tr("%1 (folio %2)")
					 .arg(label.isEmpty() ? card->name() : label,
						  QString::number(folio)));
		top->setFlags(top->flags() & ~Qt::ItemIsSelectable);
		const auto ios = card->elementData().plcMasterData().ios;
		for (int index : free) {
			const auto &io = ios.at(index);
			auto *row = new QTreeWidgetItem(top);
			row->setText(0, QString::number(index + 1));
			row->setText(1, ElementData::translatedPlcIOType(io.type));
			row->setText(2, io.address);
			row->setText(3, io.functionText);
			m_entries.insert(row, {card, index});
			if (!first) first = row;
		}
		top->setExpanded(true);
	}
	if (first) {
		m_tree->setCurrentItem(first);
	} else {
		m_message->setText(tr("No PLC card of this project has a free entry."));
		m_place->setEnabled(false);
		m_choose->setEnabled(false);
	}
	currentChanged();
}

int PlcChannelDialog::currentType() const
{
	const auto entry = m_entries.value(m_tree->currentItem());
	if (!entry.first) return -1;
	const auto ios = entry.first->elementData().plcMasterData().ios;
	if (entry.second < 0 || entry.second >= ios.size()) return -1;
	return int(ios.at(entry.second).type);
}

/**
	@return the symbol to draw an entry of @a type of the card picked with:
	the one the user chose, else that of the card's device type, else that
	of the collection
*/
ElementsLocation PlcChannelDialog::symbolFor(int type) const
{
	if (m_symbols.contains(type)) return m_symbols.value(type);
	const auto io_type = ElementData::PlcIOType(type);
	const ElementsLocation own = PlcChannelPlacement::typeSymbol(
				m_entries.value(m_tree->currentItem()).first, io_type);
	return own.exist() ? own : PlcChannelPlacement::librarySymbol(io_type);
}

/**
	@return the symbol to draw the entry picked with: the one the user
	chose, else the one its device type gives this very entry
*/
ElementsLocation PlcChannelDialog::currentSymbol() const
{
	const int type = currentType();
	if (!m_symbols.contains(type)) {
		const auto entry = m_entries.value(m_tree->currentItem());
		const ElementsLocation own =
				PlcChannelPlacement::typeSymbols(entry.first).value(entry.second);
		if (own.exist()) return own;
	}
	return symbolFor(type);
}

void PlcChannelDialog::currentChanged()
{
	const int type = currentType();
	m_place->setEnabled(type >= 0);
	m_choose->setEnabled(type >= 0);
	if (type < 0) {
		m_symbol->clear();
		return;
	}
	const ElementsLocation symbol = currentSymbol();
	m_symbol->setText(symbol.exist() ? symbol.name()
									 : tr("none: choose a PLC channel symbol"));
}

void PlcChannelDialog::chooseSymbol()
{
	const int type = currentType();
	if (type < 0) return;
	const ElementsLocation chosen = ElementDialog::getOpenElementLocation(this);
	if (!chosen.exist()) return;
	if (!PlcChannelPlacement::isChannelSymbol(chosen)) {
		m_message->setText(
				tr("%1 is not a PLC channel symbol: its type must be "
				   "Slave, its state PLC slave.").arg(chosen.name()));
		return;
	}
	m_message->clear();
	m_symbols.insert(type, chosen);
	currentChanged();
}

void PlcChannelDialog::place()
{
	const auto entry = m_entries.value(m_tree->currentItem());
	if (!entry.first) return;
	if (!currentSymbol().exist()) {
		m_message->setText(tr("Choose the symbol to draw this channel with."));
		return;
	}
	const auto ios = entry.first->elementData().plcMasterData().ios;
	m_entry_symbols = PlcChannelPlacement::typeSymbols(entry.first);
	for (int i = 0 ; i < ios.size() ; ++i)
		if (m_symbols.contains(int(ios.at(i).type))) m_entry_symbols.remove(i);
		//The other types of the card's entries take the symbol of the
		//device type or the collection, when there is one, so that going
		//on does not stop at the first entry of another type
	for (const auto &io : ios) {
		const int other = int(io.type);
		if (m_symbols.contains(other)) continue;
		const ElementsLocation found = symbolFor(other);
		if (found.exist()) m_symbols.insert(other, found);
	}
	m_card = entry.first;
	m_entry = entry.second;
	accept();
}
