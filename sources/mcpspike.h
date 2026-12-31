// Throwaway: does an MCP server inside QElectroTech work? Never a pull request.
#pragma once
#include "scripting/qetscripting.h"
#include <qetproject.h>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <iostream>
#include <list>
#include <memory>
#include <string>
#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#endif

namespace McpSpike {
inline const char *MARK = "@@MCP@@";

inline void put(const QByteArray &line)
{
	fwrite(line.constData(), 1, size_t(line.size()), stdout);
	fputc('\n', stdout);
	fflush(stdout);
}
inline QByteArray json(const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact); }

// The second process: keeps projects open
inline int worker()
{
	struct Open { QString key; std::shared_ptr<QETProject> project; };
	std::list<Open> open;
	const int keep = qEnvironmentVariableIntValue("QET_SPIKE_KEEP");
	std::string line;
	while (std::getline(std::cin, line)) {
		const QJsonObject q = QJsonDocument::fromJson(QByteArray::fromStdString(line)).object();
		if (q["op"].toString() == "crash") { fprintf(stdout, "stray print\n"); fflush(stdout); abort(); }
		if (q["op"].toString() == "hang") for (;;) {}
		QElapsedTimer t; t.start();
		const QFileInfo fi(q["path"].toString());
		const QString key = fi.absoluteFilePath() + '|' + QString::number(fi.size()) + '|'
			+ QString::number(fi.lastModified().toMSecsSinceEpoch());
		std::shared_ptr<QETProject> p;
		for (const Open &o : open) if (o.key == key) p = o.project;
		const bool cached = bool(p);
		if (!p) {
			p = std::make_shared<QETProject>(fi.absoluteFilePath());
			open.push_back({key, p});
			while (int(open.size()) > qMax(1, keep)) open.pop_front();
		}
		const qint64 opened = t.elapsed();
		QetScripting::LiveRun run;
		QetScripting::runSource(q["script"].toString(), "mcp", "mcp", p.get(), nullptr, &run);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QCoreApplication::processEvents();
		qint64 rss = 0;
		QFile f("/proc/self/statm");
		if (f.open(QIODevice::ReadOnly)) rss = f.readAll().split(' ').value(1).toLongLong() * 4096 / 1048576;
		put(MARK + json({{"state", int(p->state())}, {"log", QJsonArray::fromStringList(run.log)},
			{"error", run.error}, {"cached", cached}, {"open_ms", opened},
			{"total_ms", t.elapsed()}, {"rss_mb", rss}}));
	}
	return 0;
}

// The first process: speaks MCP, opens nothing itself
inline int front()
{
	QProcess w;
	w.setProcessChannelMode(QProcess::ForwardedErrorChannel);
	int starts = 0;
	auto ask = [&](const QJsonObject &q) -> QJsonObject {
		if (w.state() != QProcess::Running) {
			w.start(QCoreApplication::applicationFilePath(), {"--mcp-worker"});
			if (!w.waitForStarted(10000)) return {{"error", "worker did not start: " + w.errorString()}};
			++starts;
		}
		w.readAllStandardOutput();
		w.write(json(q) + '\n');
		QElapsedTimer t; t.start();
		const int limit = q["timeout_ms"].toInt(120000);
		for (;;) {
			while (w.canReadLine()) {
				const QByteArray l = w.readLine().trimmed();
				if (!l.startsWith(MARK)) continue;
				QJsonObject r = QJsonDocument::fromJson(l.mid(int(strlen(MARK)))).object();
				r["worker_starts"] = starts;
				return r;
			}
			if (w.state() != QProcess::Running) return {{"error", "QElectroTech stopped unexpectedly"}, {"worker_starts", starts}};
			if (t.elapsed() > limit) { w.kill(); w.waitForFinished(5000); return {{"error", "timed out"}, {"worker_starts", starts}}; }
			w.waitForReadyRead(200);
		}
	};
	std::string line;
	while (std::getline(std::cin, line)) {
		const QJsonObject m = QJsonDocument::fromJson(QByteArray::fromStdString(line)).object();
		const QString method = m["method"].toString();
		if (!m.contains("id")) continue;
		QJsonObject r{{"jsonrpc", "2.0"}, {"id", m["id"]}};
		if (method == "initialize")
			r["result"] = QJsonObject{{"protocolVersion", m["params"].toObject()["protocolVersion"]},
				{"capabilities", QJsonObject{{"tools", QJsonObject{}}}},
				{"serverInfo", QJsonObject{{"name", "qet-native-spike"}, {"version", "0"}}}};
		else if (method == "tools/list") {
			const QJsonObject s{{"type", "string"}};
			r["result"] = QJsonObject{{"tools", QJsonArray{QJsonObject{{"name", "qet_spike"},
				{"description", "Run a script on a QElectroTech project and return what it logs."},
				{"inputSchema", QJsonObject{{"type", "object"}, {"properties", QJsonObject{
					{"path", s}, {"script", s}, {"op", s}}}}}}}}};
		} else if (method == "tools/call") {
			const QJsonObject a = ask(m["params"].toObject()["arguments"].toObject());
			r["result"] = QJsonObject{{"content", QJsonArray{QJsonObject{{"type", "text"},
				{"text", QString::fromUtf8(json(a))}}}}, {"isError", !a["error"].toString().isEmpty()}};
		} else if (method == "ping") r["result"] = QJsonObject{};
		else r["error"] = QJsonObject{{"code", -32601}, {"message", "method not found"}};
		put(json(r));
	}
	w.closeWriteChannel();
	if (!w.waitForFinished(5000)) w.kill();
	return 0;
}
}
