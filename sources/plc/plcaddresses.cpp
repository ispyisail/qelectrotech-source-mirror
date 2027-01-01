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
#include "plcaddresses.h"

#include "../diagram.h"
#include "../qetgraphicsitem/element.h"
#include "../undocommand/changeelementdatacommand.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QVBoxLayout>

namespace
{
	const char *BaseKey = "plcaddresses/base";
	const char *WordKey = "plcaddresses/word";

		/// The digits a number of the base @p base is written with
	QString digits(int base)
	{
		return base == 16 ? QStringLiteral("0-9A-Fa-f")
						  : base == 8 ? QStringLiteral("0-7")
									  : QStringLiteral("0-9");
	}

		/// @p number as it is written in the place of @p like
	QString written(qulonglong number, int base, const QString &like)
	{
		const QString text = QString::number(number, base);
		const bool small = like != like.toUpper();
		return (small ? text : text.toUpper())
				.rightJustified(like.size(), QLatin1Char('0'));
	}
}

/**
	@return @p count addresses, the first being @p first. None, and why in
	@p error, when @p first does not end in a number of the base, or when
	words are counted and it has no word or a point outside its word.
*/
QStringList PlcAddresses::series(const QString &first, int count,
								 Counting counting, QString *error)
{
	const auto fail = [error](const QString &why) {
		if (error) *error = why;
		return QStringList();
	};
	const QString text = first.trimmed();
		//The point is the last number, the word the number before the sign
	const QRegularExpression point(
				QStringLiteral("^(.*?)([%1]+)$").arg(digits(counting.base)));
	const QRegularExpressionMatch match = point.match(text);
	QString head = match.captured(1);
	const QString last = match.captured(2);
	if (!match.hasMatch()
		|| (!head.isEmpty() && head.back().isDigit()))
		return fail(tr("%1 does not end in a number of this counting.")
					.arg(text));
	bool ok = false;
	qulonglong number = last.toULongLong(&ok, counting.base);
	if (!ok) return fail(tr("The number of %1 is too large.").arg(text));

	QString sign, word_text;
	qulonglong word = 0;
	if (counting.word > 0) {
		const QRegularExpression before(
					QStringLiteral("^(.*?)([%1]+)([^0-9A-Za-z]+)$")
					.arg(digits(counting.base)));
		const QRegularExpressionMatch found = before.match(head);
		if (!found.hasMatch()
			|| (!found.captured(1).isEmpty()
				&& found.captured(1).back().isDigit()))
			return fail(tr("%1 has no word before the point.").arg(text));
		if (number >= qulonglong(counting.word))
			return fail(tr("The point of %1 is outside its word.").arg(text));
		head = found.captured(1);
		word_text = found.captured(2);
		sign = found.captured(3);
		word = word_text.toULongLong(&ok, counting.base);
		if (!ok) return fail(tr("The number of %1 is too large.").arg(text));
	}

	QStringList addresses;
	for (int i = 0 ; i < count ; ++i) {
		const QString middle = counting.word > 0
				? written(word, counting.base, word_text) + sign : QString();
		addresses << head + middle + written(number, counting.base, last);
		++number;
		if (counting.word > 0 && number == qulonglong(counting.word)) {
			number = 0;
			++word;
		}
	}
	return addresses;
}

bool PlcAddresses::isCard(const Element *element)
{
	if (!element) return false;
	const ElementData data = element->elementData();
	return data.m_type == ElementData::Master
			&& data.m_master_type == ElementData::PLC
			&& !data.plcMasterData().ios.isEmpty();
}

QUndoCommand *PlcAddresses::apply(
		Element *card, const QMap<ElementData::PlcIOType, QString> &first,
		Counting counting, QString *error)
{
	if (!isCard(card)) return nullptr;
	ElementData data = card->elementData();
	ElementData::PlcMasterData plc = data.plcMasterData();
	const QVector<ElementData::PlcIO> old = plc.ios;
	for (auto it = first.cbegin() ; it != first.cend() ; ++it) {
		if (it.value().trimmed().isEmpty()) continue;
		QList<int> points;
		for (int i = 0 ; i < plc.ios.size() ; ++i)
			if (plc.ios.at(i).type == it.key()) points << i;
		const QStringList addresses =
				series(it.value(), int(points.size()), counting, error);
		if (addresses.size() != points.size()) return nullptr;
		for (int i = 0 ; i < points.size() ; ++i)
			plc.ios[points.at(i)].address = addresses.at(i);
	}
	if (plc.ios == old) return nullptr;
	data.setPlcMasterData(plc);
	auto *undo = new ChangeElementDataCommand(card, data);
	undo->setText(tr("Set the addresses of a PLC card"));
	return undo;
}

/**
	@brief PlcAddressesDialog::PlcAddressesDialog
	@param card : the PLC card
	@param parent : parent widget
*/
PlcAddressesDialog::PlcAddressesDialog(Element *card, QWidget *parent) :
	QDialog(parent),
	m_card(card)
{
	setWindowTitle(tr("Card addresses"));
	auto *layout = new QVBoxLayout(this);
	auto *form = new QFormLayout();
	layout->addLayout(form);

	const ElementData data = card->elementData();
	for (const ElementData::PlcIO &io : data.plcMasterData().ios)
		++m_count[io.type];
	for (auto it = m_count.cbegin() ; it != m_count.cend() ; ++it) {
		auto *edit = new QLineEdit(this);
		edit->setObjectName(QStringLiteral("plcFirst_")
							+ ElementData::plcIOTypeToString(it.key()));
		edit->setToolTip(tr("The other addresses are counted on from this one. Empty, they stay as they are."));
		form->addRow(tr("First address, %1")
					 .arg(ElementData::translatedPlcIOType(it.key())), edit);
		connect(edit, &QLineEdit::textChanged,
				this, &PlcAddressesDialog::showLast);
		m_first.insert(it.key(), edit);
	}

	m_base = new QComboBox(this);
	m_base->setObjectName(QStringLiteral("plcBase"));
	m_base->addItem(tr("Decimal"), 10);
	m_base->addItem(tr("Octal"), 8);
	m_base->addItem(tr("Hexadecimal"), 16);
	form->addRow(tr("Counting"), m_base);
	m_word = new QComboBox(this);
	m_word->setObjectName(QStringLiteral("plcWord"));
	m_word->addItem(tr("No words"), 0);
	for (int points : {8, 16, 32})
		m_word->addItem(tr("%n point(s)", nullptr, points), points);
	m_word->setToolTip(tr("When a word is full, the number before the point goes up: I0.7 is followed by I1.0."));
	form->addRow(tr("Points in a word"), m_word);
	const QSettings settings;
	m_base->setCurrentIndex(
				qMax(0, m_base->findData(settings.value(BaseKey, 10).toInt())));
	m_word->setCurrentIndex(
				qMax(0, m_word->findData(settings.value(WordKey, 0).toInt())));
	connect(m_base, &QComboBox::currentIndexChanged,
			this, &PlcAddressesDialog::showLast);
	connect(m_word, &QComboBox::currentIndexChanged,
			this, &PlcAddressesDialog::showLast);

	m_last = new QLabel(this);
	m_last->setObjectName(QStringLiteral("plcLast"));
	m_last->setWordWrap(true);
	layout->addWidget(m_last);

	auto *buttons = new QDialogButtonBox(
				QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttons, &QDialogButtonBox::accepted,
			this, &PlcAddressesDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected,
			this, &PlcAddressesDialog::reject);
	layout->addWidget(buttons);
	showLast();
}

PlcAddresses::Counting PlcAddressesDialog::counting() const
{
	return {m_base->currentData().toInt(), m_word->currentData().toInt()};
}

QMap<ElementData::PlcIOType, QString> PlcAddressesDialog::first() const
{
	QMap<ElementData::PlcIOType, QString> first;
	for (auto it = m_first.cbegin() ; it != m_first.cend() ; ++it)
		first.insert(it.key(), it.value()->text());
	return first;
}

/**
	Show from which to which address each type goes, or what is wrong.
*/
void PlcAddressesDialog::showLast()
{
	QStringList lines;
	for (auto it = m_first.cbegin() ; it != m_first.cend() ; ++it) {
		if (it.value()->text().trimmed().isEmpty()) continue;
		QString error;
		const QStringList addresses = PlcAddresses::series(
					it.value()->text(), m_count.value(it.key()),
					counting(), &error);
		lines << (addresses.isEmpty()
				  ? error
				  : tr("%1 to %2").arg(addresses.first(), addresses.last()));
	}
	m_last->setText(lines.join(QLatin1Char('\n')));
}

/**
	Stay open while an address cannot be counted on from: the reason is
	shown in the window.
*/
void PlcAddressesDialog::accept()
{
	for (auto it = m_first.cbegin() ; it != m_first.cend() ; ++it) {
		if (!it.value()->text().trimmed().isEmpty()
			&& PlcAddresses::series(it.value()->text(),
									m_count.value(it.key()),
									counting()).isEmpty()) {
			it.value()->setFocus();
			it.value()->selectAll();
			return;
		}
	}
	QSettings settings;
	settings.setValue(BaseKey, counting().base);
	settings.setValue(WordKey, counting().word);
	QDialog::accept();
}

void PlcAddressesDialog::askFor(Element *card, QWidget *parent)
{
	if (!PlcAddresses::isCard(card) || !card->diagram()) return;
	const QPointer<Element> asked = card;
	PlcAddressesDialog dialog(card, parent);
	if (dialog.exec() != QDialog::Accepted || !asked || !asked->diagram())
		return;
	if (QUndoCommand *undo = PlcAddresses::apply(asked, dialog.first(),
												 dialog.counting()))
		asked->diagram()->undoStack().push(undo);
}
