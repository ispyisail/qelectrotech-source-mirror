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
#include "contactdevicedialog.h"

#include "../devicebyid.h"
#include "../diagram.h"
#include "../qetgraphicsitem/element.h"
#include "../utils/qetsettings.h"
#include "linksingleelementwidget.h"

#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPointer>
#include <QVBoxLayout>

/**
	@brief ContactDeviceDialog::ContactDeviceDialog
	@param contact : the contact just placed
	@param parent : parent widget
*/
ContactDeviceDialog::ContactDeviceDialog(Element *contact, QWidget *parent) :
	QDialog(parent),
	m_contact(contact)
{
	setWindowTitle(tr("Device of the contact"));
	auto *layout = new QVBoxLayout(this);
	m_device = new LinkSingleElementWidget(contact, this);
	layout->addWidget(m_device);

	auto *buttons = new QDialogButtonBox(
				QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	layout->addWidget(buttons);
	connect(buttons, &QDialogButtonBox::accepted,
			this, &ContactDeviceDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	if (auto *id = m_device->findChild<QLineEdit *>(QStringLiteral("m_id_field")))
		id->setFocus();
}

/**
	Link the contact. Stay open while no device has the ID typed: the
	reason is shown under it.
*/
void ContactDeviceDialog::accept()
{
	auto *id = m_device->findChild<QLineEdit *>(QStringLiteral("m_id_field"));
		//Some systems leave the focus in the field when OK is clicked: the
		//ID is taken when it leaves
	if (id) id->clearFocus();
	const bool typed = id && !id->text().trimmed().isEmpty();
	m_device->apply();
	if (typed && m_contact && m_contact->isFree()
		&& DeviceById::waitingId(m_contact).isEmpty()) {
		id->setFocus();
		id->selectAll();
		return;
	}
	QDialog::accept();
}

/**
	@return true if the setting is on and @p symbol is a contact without
	device; not for a PLC channel, which belongs to an entry of a card
*/
bool ContactDeviceDialog::asksFor(Element *symbol)
{
	return symbol && QetSettings::askDevicePlacingContact()
			&& symbol->linkType() == Element::Slave && symbol->isFree()
			&& symbol->elementData().m_slave_type != ElementData::PLCSlave;
}

/**
	Ask the device of @p contact and link it. Cancel leaves the contact as
	it was placed.
*/
bool ContactDeviceDialog::askFor(Element *contact, QWidget *parent)
{
	if (!contact || !contact->diagram()) return true;
	ContactDeviceDialog dialog(contact, parent);
	return dialog.exec() == QDialog::Accepted;
}
