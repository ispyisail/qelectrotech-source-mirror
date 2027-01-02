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
#include "diagrameventplacepaneldevices.h"

#include "../diagram.h"
#include "../panel/panellayout.h"
#include "../panel/panelsnap.h"
#include "../qetgraphicsitem/element.h"
#include "../qetgraphicsitem/qetshapeitem.h"
#include "../qetproject.h"

#include <QCursor>
#include <QGraphicsRectItem>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsView>
#include <QPen>
#include <QSet>
#include <QTimer>
#include <QUndoStack>

DiagramEventPlacePanelDevices::DiagramEventPlacePanelDevices(
		Diagram *diagram, const QList<PanelBuilder::Candidate> &devices) :
	DiagramEventInterface(diagram)
{
	for (const auto &device : devices) {
		if (device.element && device.width_mm > 0 && device.height_mm > 0) {
			m_devices << Device{device, device.element, nullptr};
		}
	}
	if (m_devices.isEmpty()) {
		return;
	}
	m_outline = new QGraphicsRectItem;
	m_outline->setZValue(1e6);
	m_outline->setAcceptedMouseButtons(Qt::NoButton);
	QPen pen(QColor(230, 0, 120), 2);
	pen.setCosmetic(true);
	m_outline->setPen(pen);
	m_outline->setBrush(QColor(230, 0, 120, 40));
	m_label = new QGraphicsSimpleTextItem(m_outline);
	m_label->setAcceptedMouseButtons(Qt::NoButton);
	m_label->setFlag(QGraphicsItem::ItemIgnoresTransformations);
	m_outline->hide();
	m_diagram->addItem(m_outline);
	m_running = true;
		//Where the pointer is now, when it is over the folio
	for (auto *view : m_diagram->views()) {
		if (view->underMouse()) {
			m_pointer = view->mapToScene(
						view->viewport()->mapFromGlobal(QCursor::pos()));
			m_outline->show();
		}
	}
	next();
	init();
		//An undo, or anything else which changes the layout meanwhile
	connect(&m_diagram->undoStack(), &QUndoStack::indexChanged, this, [this] {
		if (m_running && !m_placing) {
			next();
		}
	});
}

DiagramEventPlacePanelDevices::~DiagramEventPlacePanelDevices()
{
	PanelSnap::end();
	delete m_outline;
	if (m_diagram) {
		for (auto *view : m_diagram->views()) {
			view->setContextMenuPolicy(Qt::DefaultContextMenu);
		}
	}
}

/**
	@brief DiagramEventPlacePanelDevices::init
	Also called when the folio has deleted the tool before this one, which
	ended the snapping
*/
void DiagramEventPlacePanelDevices::init()
{
	startSnap();
	for (auto *view : m_diagram->views()) {
		view->setContextMenuPolicy(Qt::NoContextMenu);
	}
}

QString DiagramEventPlacePanelDevices::current() const
{
	return m_current < 0 ? QString() : m_devices.at(m_current).device.label;
}

/**
	@brief DiagramEventPlacePanelDevices::mousePressEvent
	Left click: the device goes where its outline is, and the next one
	follows. A click beside the mounting surfaces does nothing, nor one on
	a surface too small for the device.
	@param event
*/
void DiagramEventPlacePanelDevices::mousePressEvent(
		QGraphicsSceneMouseEvent *event)
{
	if (!m_running) {
		return;
	}
	if (event->button() == Qt::RightButton) {
		event->setAccepted(true);
		return;
	}
	if (event->button() != Qt::LeftButton) {
		return;
	}
	event->setAccepted(true);
	if (m_diagram->isReadOnly()) {
		return;
	}
	if (!m_devices.at(m_current).element) {
		next();
		return;
	}
	follow(event->scenePos());
	auto *surface = surfaceAt(m_pointer);
	auto &device = m_devices[m_current];
	if (!surface || !device.device.fits(PanelLayout(surface))) {
		return;
	}
	m_placing = true;
	device.picture = PanelBuilder::placeDevice(
				surface, device.device, m_outline->pos());
	m_placing = false;
	if (!device.picture) {
		return;
	}
	emit devicePlaced();
	next();
}

/**
	@brief DiagramEventPlacePanelDevices::mouseReleaseEvent
	The right button stops the tool when it is released: a folio without a
	tool opens its context menu on the press
	@param event
*/
void DiagramEventPlacePanelDevices::mouseReleaseEvent(
		QGraphicsSceneMouseEvent *event)
{
	if (m_running && event->button() == Qt::RightButton) {
		event->setAccepted(true);
		stop();
	}
}

void DiagramEventPlacePanelDevices::mouseMoveEvent(
		QGraphicsSceneMouseEvent *event)
{
	if (!m_running) {
		return;
	}
	m_outline->show();
	follow(event->scenePos());
	event->setAccepted(true);
}

/**
	@brief DiagramEventPlacePanelDevices::next
	The first device still to place gets to the pointer, the tool ends
	without one
*/
void DiagramEventPlacePanelDevices::next()
{
	QSet<Element *> placed;
	for (const auto &candidate : PanelBuilder::candidates(m_diagram)) {
		if (candidate.placed) {
			placed << candidate.element;
		}
	}
	const auto folios = m_diagram->project()->diagrams();
	m_current = -1;
	int waiting = 0;
	for (int i = 0; i < m_devices.size(); ++i) {
		const auto &device = m_devices.at(i);
			//Symbols deleted in the meantime, alone or with their folio,
			//and what is placed by now; a device checked although it was
			//placed gets another picture
		if (!device.element || !folios.contains(device.element->diagram())
			|| (device.picture && device.picture->diagram())
			|| (!device.device.placed && placed.contains(device.element))) {
			continue;
		}
		if (++waiting == 1) {
			m_current = i;
		}
	}
	if (m_current < 0) {
		stop();
		return;
	}
	const auto &device = m_devices.at(m_current).device;
	m_label->setText(waiting > 1
			? tr("%1 (%n more)", "the device to place, and how many follow",
				 waiting - 1).arg(device.label)
			: device.label);
	startSnap();
	follow(m_pointer);
}

/**
	@brief DiagramEventPlacePanelDevices::startSnap
	The device at the pointer stops at what is on the layout now
*/
void DiagramEventPlacePanelDevices::startSnap()
{
	if (m_current < 0) {
		return;
	}
	const auto &device = m_devices.at(m_current);
	PanelSnap::begin(m_diagram,
					 QSizeF(device.device.width_mm, device.device.height_mm),
					 device.device.rail_axis_mm, device.element);
}

/**
	@brief DiagramEventPlacePanelDevices::follow
	The outline with its middle at @a pointer, as large as the device is on
	the surface there. Neither the grid nor snapping takes the middle off
	the surface: the device would not belong to it.
	@param pointer
*/
void DiagramEventPlacePanelDevices::follow(const QPointF &pointer)
{
	m_pointer = pointer;
	auto *surface = surfaceAt(pointer);
	const QRectF plate = surface ? PanelLayout(surface).sceneRect() : QRectF();
	if (!surface) {
		const auto surfaces = PanelLayout::surfaces(m_diagram);
		surface = surfaces.isEmpty() ? nullptr : surfaces.first();
	}
	const double k = surface ? PanelLayout(surface).mmPerUnit() : 1;
	const auto &device = m_devices.at(m_current).device;
	const QSizeF size(device.width_mm / k, device.height_mm / k);
	const QPointF corner = pointer
			- QPointF(size.width() / 2, size.height() / 2);
	QPointF pos = Diagram::snapToGrid(corner);
	PanelSnap::snap(corner, &pos);
	if (!plate.isNull() && !plate.contains(pos + pointer - corner)) {
		pos = corner;
	}
	m_outline->setRect(QRectF(QPointF(), size));
	m_outline->setPos(pos);
	m_label->setPos(size.width(), size.height());
}

QetShapeItem *DiagramEventPlacePanelDevices::surfaceAt(
		const QPointF &pos) const
{
	for (auto *surface : PanelLayout::surfaces(m_diagram)) {
		if (PanelLayout(surface).sceneRect().contains(pos)) {
			return surface;
		}
	}
	return nullptr;
}

/**
	@brief DiagramEventPlacePanelDevices::stop
	The folio deletes the tool a moment later: until then it holds back the
	context menu, which Windows opens after the release
*/
void DiagramEventPlacePanelDevices::stop()
{
	m_running = false;
	if (m_outline) {
		m_outline->hide();
	}
	PanelSnap::end();
	QTimer::singleShot(0, this, &DiagramEventPlacePanelDevices::finish);
}
