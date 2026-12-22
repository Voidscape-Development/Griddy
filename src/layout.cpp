#include "layout.hpp"
#include <obs-module.h>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>
#include <cmath>

static double sum(const QVector<double> &v, int a = 0, int n = -1)
{
	double s = 0;
	for (int i = a; i < (n < 0 ? v.size() : a + n); i++)
		s += v[i];
	return s;
}

// Approximate areas covered by each app's buttons and captions on a 9:16 frame.
const QVector<SafeZone> kSafeZones = {{"Off", 0, 0, 0, 0},
				      {"TikTok", 0.06, 0.08, 0.13, 0.20},
				      {"YouTube Shorts", 0.05, 0.08, 0.12, 0.22},
				      {"Instagram Reels", 0.05, 0.11, 0.12, 0.22}};

QRectF Layout::safeRect(double W, double H) const
{
	const SafeZone z = kSafeZones.value(safeZone, kSafeZones[0]);
	return QRectF(QPointF(z.l * W, z.t * H), QPointF((1 - z.r) * W, (1 - z.b) * H));
}

QVector<QRectF> Layout::compute(double W, double H) const
{
	if (safeFit && safeZone > 0) { // lay out inside the safe area instead of the full canvas
		Layout t = *this;
		t.safeFit = false;
		const QRectF a = safeRect(W, H);
		auto out = t.compute(a.width(), a.height());
		for (auto &p : out)
			p.translate(a.topLeft());
		return out;
	}
	QVector<QRectF> out;
	const double cw = W - 2 * margin, ch = H - 2 * margin;
	if (cw <= 0 || ch <= 0)
		return out;
	if (grid) {
		const int nc = int(cols.size()), nr = int(rows.size());
		const double aw = cw - (nc - 1) * gap, ah = ch - (nr - 1) * gap;
		QVector<double> c = cols, r = rows;
		for (auto &x : c)
			x *= aw / sum(cols);
		for (auto &x : r)
			x *= ah / sum(rows);
		auto span = [&](const QVector<double> &v, int a, int n) {
			return sum(v, a, n) + (n - 1) * gap;
		};
		auto ok = [&](const QRect &q) {
			return q.x() >= 0 && q.y() >= 0 && q.width() > 0 && q.height() > 0 && q.right() < nc &&
			       q.bottom() < nr;
		};
		if (aspectLock) {
			// Column weights set widths; locked slots resize their rows. Later slots first so the main slot wins.
			for (auto k = slots.size() - 1; k >= 0; k--) {
				const QRect q = slots[k].r.toRect();
				if (slots[k].aspect <= 0 || !ok(q))
					continue;
				const double want =
					span(c, q.x(), q.width()) / slots[k].aspect - (q.height() - 1) * gap;
				const double have = sum(r, q.y(), q.height());
				for (int i = q.y(); want > 0 && have > 0 && i <= q.bottom(); i++)
					r[i] *= want / have;
			}
			const double k = std::min(1.0, ah / sum(r)); // shrink uniformly when too tall
			for (auto &x : c)
				x *= k;
			for (auto &x : r)
				x *= k;
		}
		const double ox = margin + (cw - span(c, 0, nc)) / 2, oy = margin + (ch - span(r, 0, nr)) / 2;
		for (const Slot &s : slots) {
			const QRect q = s.r.toRect();
			out += ok(q) ? QRectF(ox + sum(c, 0, q.x()) + q.x() * gap, oy + sum(r, 0, q.y()) + q.y() * gap,
					      span(c, q.x(), q.width()), span(r, q.y(), q.height()))
				     : QRectF();
		}
	} else {
		const double e = 1e-3, g = gap / 2.0;
		for (const Slot &s : slots) {
			const QRectF &n = s.r;
			QRectF p(margin + n.x() * cw, margin + n.y() * ch, n.width() * cw, n.height() * ch);
			// Half a gap on every edge that doesn't touch the content border
			p.adjust(n.left() > e ? g : 0, n.top() > e ? g : 0, n.right() < 1 - e ? -g : 0,
				 n.bottom() < 1 - e ? -g : 0);
			if (aspectLock && s.aspect > 0) {
				const QSizeF sz = QSizeF(s.aspect, 1).scaled(p.size(), Qt::KeepAspectRatio);
				p = QRectF(p.center() - QPointF(sz.width(), sz.height()) / 2, sz);
			}
			out += p;
		}
	}
	for (auto &p : out) {
		if (mirror)
			p.moveLeft(W - p.right());
		if (mirrorV)
			p.moveTop(H - p.bottom());
	}
	QRectF b; // slide the group through the space it leaves free
	for (const auto &p : out)
		b |= p;
	auto shift = [](int pos, double before, double after) {
		return (pos - 50) / 50.0 * std::max(0.0, pos < 50 ? before : after);
	};
	const QPointF d(shift(posX, b.left() - margin, W - margin - b.right()),
			shift(posY, b.top() - margin, H - margin - b.bottom()));
	for (auto &p : out)
		p.translate(d);
	return out;
}

// Weight vector and range of the axis the main slot only partially spans.
static QVector<double> *mainSpan(Layout &L, int &a, int &n)
{
	if (!L.grid || L.slots.isEmpty())
		return nullptr;
	const QRect r = L.slots[0].r.toRect();
	if (r.width() < L.cols.size())
		return a = r.x(), n = r.width(), &L.cols;
	if (r.height() < L.rows.size())
		return a = r.y(), n = r.height(), &L.rows;
	return nullptr;
}

int Layout::mainPct() const
{
	int a, n;
	auto *v = mainSpan(const_cast<Layout &>(*this), a, n);
	return v ? qRound(100 * sum(*v, a, n) / sum(*v)) : -1;
}

void Layout::setMainPct(int pct)
{
	int a, n;
	auto *v = mainSpan(*this, a, n);
	if (!v)
		return;
	const double t = sum(*v), in = sum(*v, a, n), p = qBound(5, pct, 95) / 100.0;
	for (int i = 0; i < v->size(); i++)
		(*v)[i] *= (i >= a && i < a + n) ? p * t / in : (1 - p) * t / (t - in);
}

void Layout::toFree()
{
	Layout t = *this;
	t.gap = t.margin = 0;
	t.aspectLock = t.mirror = t.mirrorV = t.safeFit = false;
	const auto rs = t.compute(1, 1);
	for (int i = 0; i < slots.size(); i++)
		slots[i].r = rs[i];
	grid = false;
}

// Index of the weight boundary closest to fraction f.
static int nearest(const QVector<double> &v, double f)
{
	int best = 0;
	for (int i = 1; i <= v.size(); i++)
		if (std::abs(sum(v, 0, i) / sum(v) - f) < std::abs(sum(v, 0, best) / sum(v) - f))
			best = i;
	return best;
}

void Layout::toGrid()
{
	for (Slot &s : slots) {
		const int x0 = std::min(nearest(cols, s.r.left()), int(cols.size()) - 1);
		const int y0 = std::min(nearest(rows, s.r.top()), int(rows.size()) - 1);
		const int x1 = std::max(nearest(cols, s.r.right()), x0 + 1);
		const int y1 = std::max(nearest(rows, s.r.bottom()), y0 + 1);
		s.r = QRectF(x0, y0, x1 - x0, y1 - y0);
	}
	grid = true;
}

static QJsonArray toArray(const QVector<double> &v)
{
	QJsonArray a;
	for (double d : v)
		a += d;
	return a;
}

static QVector<double> toWeights(const QJsonValue &j)
{
	QVector<double> v;
	for (const QJsonValue x : j.toArray())
		if (x.toDouble() > 0)
			v += x.toDouble();
	return v.isEmpty() ? QVector<double>{1} : v;
}

QJsonObject Layout::toJson() const
{
	QJsonArray s;
	for (const Slot &x : slots)
		s += QJsonObject{{"x", x.r.x()}, {"y", x.r.y()},       {"w", x.r.width()}, {"h", x.r.height()},
				 {"fit", x.fit}, {"aspect", x.aspect}, {"shape", x.shape}};
	return {{"name", name},
		{"group", group},
		{"grid", grid},
		{"cols", toArray(cols)},
		{"rows", toArray(rows)},
		{"gap", gap},
		{"margin", margin},
		{"posX", posX},
		{"posY", posY},
		{"aspectLock", aspectLock},
		{"mirror", mirror},
		{"mirrorV", mirrorV},
		{"orient", orient},
		{"safeZone", safeZone},
		{"safeFit", safeFit},
		{"style", style},
		{"color", color},
		{"color2", color2},
		{"background", background},
		{"motion", motion},
		{"slots", s}};
}

Layout Layout::fromJson(const QJsonObject &o)
{
	Layout L;
	L.name = o["name"].toString("Layout");
	static const auto builtins = builtinLayouts(); // older files have no group: take the preset's, if any
	auto b = std::find_if(builtins.begin(), builtins.end(), [&](auto &x) { return x.name == L.name; });
	L.group = o["group"].toString(b != builtins.end() ? b->group : L.group);
	L.grid = o["grid"].toBool(true);
	L.cols = toWeights(o["cols"]);
	L.rows = toWeights(o["rows"]);
	L.gap = o["gap"].toInt(10);
	L.margin = o["margin"].toInt(0);
	L.posX = qBound(0, o["posX"].toInt(50), 100);
	L.posY = qBound(0, o["posY"].toInt(50), 100);
	L.aspectLock = o["aspectLock"].toBool(true);
	L.mirror = o["mirror"].toBool(false);
	L.mirrorV = o["mirrorV"].toBool(false);
	L.orient = qBound(0, o["orient"].toInt(), 2);
	L.safeZone = qBound(0, o["safeZone"].toInt(), int(kSafeZones.size()) - 1);
	L.safeFit = o["safeFit"].toBool(false);
	L.style = o["style"].toString();
	L.color = o["color"].toString();
	L.color2 = o["color2"].toString();
	L.background = qBound(0, o["background"].toInt(), 2);
	L.motion = qBound(0, o["motion"].toInt(), 4);
	for (const QJsonValue v : o["slots"].toArray()) {
		const auto j = v.toObject();
		L.slots += {QRectF(j["x"].toDouble(), j["y"].toDouble(), j["w"].toDouble(), j["h"].toDouble()),
			    qBound(0, j["fit"].toInt(), 2), j["aspect"].toDouble(), qBound(0, j["shape"].toInt(), 2)};
	}
	return L;
}

QVector<Layout> builtinLayouts()
{
	auto g = [](const char *n, QVector<double> c, QVector<double> r, QVector<Slot> s, int gap = 20) {
		Layout L;
		L.name = n, L.cols = c, L.rows = r, L.slots = s, L.gap = gap;
		return L;
	};
	auto f = [&](const char *n, QVector<Slot> s, int gap = 20) { // free-mode layout
		Layout L = g(n, {1}, {1}, s, gap);
		L.grid = false;
		return L;
	};
	auto s = [](double x, double y, double w = 1, double h = 1, double a = 16.0 / 9) {
		return Slot{QRectF(x, y, w, h), FitCrop, a};
	};
	auto in = [](Slot x) {
		return x.fit = FitInside, x;
	};
	auto cells = [&](int c, int r, double a = 16.0 / 9) { // c x r grid, row by row
		QVector<Slot> v;
		for (int i = 0; i < c * r; i++)
			v += s(i % c, i / c, 1, 1, a);
		return v;
	};
	auto vs = [&](const char *n, int k) { // main between two columns of k cams
		QVector<Slot> v{s(1, 0, 1, k)};
		for (int c : {0, 2})
			for (int i = 0; i < k; i++)
				v += s(c, i, 1, 1, 0);
		return g(n, {1, 3, 1}, QVector<double>(k, 1), v);
	};
	QVector<Slot> lShape{s(1, 0, 2, 2)}; // small sources left of and below the main
	for (QPoint p : {QPoint(0, 0), QPoint(0, 1), QPoint(0, 2), QPoint(1, 2), QPoint(2, 2)})
		lShape += s(p.x(), p.y());
	QVector<Layout> v;
	auto add = [&](const QString &group, QVector<Layout> ls, int o = Landscape) {
		for (Layout &L : ls)
			L.group = group, L.orient = o, v += L;
	};
	add("Podcast",
	    {
		    g("Side by Side", {1, 1}, {1}, {s(0, 0), s(1, 0)}),
		    g("Three Across", {1, 1, 1}, {1}, {s(0, 0), s(1, 0), s(2, 0)}),
		    g("Four Across", {1, 1, 1, 1}, {1}, {s(0, 0), s(1, 0), s(2, 0), s(3, 0)}),
		    g("2x2 Grid", {1, 1}, {1, 1}, {s(0, 0), s(1, 0), s(0, 1), s(1, 1)}),
		    g("2x3 Panel", {1, 1, 1}, {1, 1}, {s(0, 0), s(1, 0), s(2, 0), s(0, 1), s(1, 1), s(2, 1)}),
		    g("3x3 Grid", {1, 1, 1}, {1, 1, 1}, cells(3, 3)),
		    g("4x4 Grid", {1, 1, 1, 1}, {1, 1, 1, 1}, cells(4, 4)),
		    g("Five Across", {1, 1, 1, 1, 1}, {1},
		      {s(0, 0, 1, 1, 0.75), s(1, 0, 1, 1, 0.75), s(2, 0, 1, 1, 0.75), s(3, 0, 1, 1, 0.75),
		       s(4, 0, 1, 1, 0.75)}),
		    g("2 + 3 Rows (5)", {1, 1, 1, 1, 1, 1}, {1, 1},
		      {s(1, 0, 2, 1), s(3, 0, 2, 1), s(0, 1, 2, 1), s(2, 1, 2, 1), s(4, 1, 2, 1)}),
		    g("3 + 2 Rows (5)", {1, 1, 1, 1, 1, 1}, {1, 1},
		      {s(0, 0, 2, 1), s(2, 0, 2, 1), s(4, 0, 2, 1), s(1, 1, 2, 1), s(3, 1, 2, 1)}),
		    g("Round Table (6)", {1, 1, 1}, {1, 0.4, 1},
		      {s(0, 0), s(1, 0), s(2, 0), s(0, 2), s(1, 2), s(2, 2)}),
		    g("Pyramid (1 + 2)", {1, 1, 1, 1}, {1, 1}, {s(1, 0, 2, 1), s(0, 1, 2, 1), s(2, 1, 2, 1)}),
		    f("Interview", {s(0, 0, 0.65, 1), s(0.65, 0, 0.35, 1)}),
		    g("Talk Show", {1, 1.4, 1}, {1}, {s(1, 0), s(0, 0, 1, 1, 0), s(2, 0, 1, 1, 0)}),
		    g("Host + 2 Guests", {1, 1}, {2, 1}, {s(0, 0, 2, 1), s(0, 1), s(1, 1)}),
		    f("Debate", {s(0, 0, 0.38, 1, 0), s(0.62, 0, 0.38, 1, 0), s(0.38, 0.25, 0.24, 0.5)}),
		    g("Co-Hosts + Guest", {1, 2}, {1, 1}, {s(1, 0, 1, 2), s(0, 0), s(0, 1)}),
		    g("Host + 4 Guests", {2, 1, 1}, {1, 1}, {s(0, 0, 1, 2), s(1, 0), s(2, 0), s(1, 1), s(2, 1)}),
	    });
	add("eSports",
	    {
		    g("Main + Stacked", {2, 1}, {1, 1}, {s(0, 0, 1, 2), s(1, 0), s(1, 1)}),
		    g("Main + Side Column (3)", {3, 1}, {1, 1, 1}, {s(0, 0, 1, 3), s(1, 0), s(1, 1), s(1, 2)}),
		    g("Main + Side Column (4)", {4, 1}, {1, 1, 1, 1},
		      {s(0, 0, 1, 4), s(1, 0), s(1, 1), s(1, 2), s(1, 3)}),
		    g("Main + Top Strip", {1, 1, 1}, {1, 3}, {s(0, 1, 3, 1), s(0, 0), s(1, 0), s(2, 0)}),
		    g("Main + Bottom Strip", {1, 1, 1}, {3, 1}, {s(0, 0, 3, 1), s(0, 1), s(1, 1), s(2, 1)}),
		    g("Main + Team Strip (5)", {1, 1, 1, 1, 1}, {4, 1},
		      {s(0, 0, 5, 1), s(0, 1), s(1, 1), s(2, 1), s(3, 1), s(4, 1)}),
		    g("Main + Flanking", {1, 3, 1}, {1}, {s(1, 0), s(0, 0, 1, 1, 0), s(2, 0, 1, 1, 0)}),
		    vs("Team vs Team (2v2)", 2),
		    vs("Team vs Team (3v3)", 3),
		    g("Team vs Team (5v5)", {1, 1, 1, 1, 1}, {1, 4, 1},
		      {s(0, 1, 5, 1), s(0, 0), s(1, 0), s(2, 0), s(3, 0), s(4, 0), s(0, 2), s(1, 2), s(2, 2), s(3, 2),
		       s(4, 2)}),
		    vs("Tournament Bracket (8)", 4),
		    f("Main + Corner Cams (4)",
		      {s(0, 0), s(0.02, 0.03, 0.2, 0.2), s(0.78, 0.03, 0.2, 0.2), s(0.02, 0.77, 0.2, 0.2),
		       s(0.78, 0.77, 0.2, 0.2)},
		      0),
		    f("Main + Minimap", {s(0, 0), s(0.02, 0.04, 0.18, 0.32, 1)}, 0),
		    g("Dual Game (Split Screen)", {1, 2, 1, 1, 2, 1}, {2, 1},
		      {s(0, 0, 3, 1), s(3, 0, 3, 1), s(1, 1), s(4, 1)}),
		    f("Quad Game", {s(0, 0, 0.5, 0.5), s(0.5, 0, 0.5, 0.5), s(0, 0.5, 0.5, 0.5), s(0.5, 0.5, 0.5, 0.5),
				    s(0.4, 0.4, 0.2, 0.2)}),
		    g("Caster Desk", {1, 1, 1, 1}, {3, 1}, {s(0, 0, 4, 1), s(0, 1), s(3, 1)}),
		    g("L-Shape (1 + 5)", {1, 1, 1}, {1, 1, 1}, lShape),
		    g("Versus", {1, 1, 1, 1}, {2, 1}, {s(0, 0, 2, 1), s(2, 0, 2, 1), s(0, 1), s(3, 1)}),
	    });
	add("Overlays",
	    {
		    f("Picture in Picture", {s(0, 0), s(0.72, 0.7, 0.25, 0.25)}, 0),
		    f("PiP Top Right", {s(0, 0), s(0.72, 0.05, 0.25, 0.25)}, 0),
		    f("Two Corner PiP", {s(0, 0), s(0.03, 0.7, 0.25, 0.25), s(0.72, 0.7, 0.25, 0.25)}, 0),
		    f("Three Corner PiP",
		      {s(0, 0), s(0.03, 0.7, 0.25, 0.25), s(0.72, 0.7, 0.25, 0.25), s(0.72, 0.05, 0.25, 0.25)}, 0),
		    f("Split + Center PiP", {s(0, 0, 0.5, 1, 0), s(0.5, 0, 0.5, 1, 0), s(0.39, 0.68, 0.22, 0.28)}, 0),
		    f("PiP Bottom Left", {s(0, 0), s(0.03, 0.7, 0.25, 0.25)}, 0),
		    f("PiP Top Left", {s(0, 0), s(0.03, 0.05, 0.25, 0.25)}, 0),
		    g("Screen + Facecam", {3, 1}, {1}, {s(0, 0), s(1, 0, 1, 1, 0)}),
		    g("Screen + Facecam + Chat", {3, 1}, {1, 2}, {s(0, 0, 1, 2), s(1, 0), s(1, 1, 1, 1, 0)}),
		    g("Screen + Cam Sidebar", {5, 1}, {1}, {in(s(0, 0, 1, 1, 0)), s(1, 0, 1, 1, 0)}),
		    g("Slides + Speaker", {3, 1}, {1}, {s(0, 0, 1, 1, 4.0 / 3), s(1, 0, 1, 1, 0)}),
		    g("Reaction", {3, 2}, {1}, {s(0, 0), s(1, 0, 1, 1, 0)}),
		    f("Lower Third Cam", {s(0, 0), s(0.2, 0.76, 0.6, 0.2, 0)}, 0),
	    });
	add("Portrait",
	    {
		    g("Vertical: Game + Cam", {1}, {1, 2}, {s(0, 0), s(0, 1, 1, 1, 0)}),
		    g("Vertical: Game + 2 Cams", {1}, {1, 1, 1}, {s(0, 0), s(0, 1, 1, 1, 0), s(0, 2, 1, 1, 0)}),
		    g("Vertical: Game + 2 Cams Side by Side", {1, 1}, {1, 1},
		      {s(0, 0, 2, 1), s(0, 1, 1, 1, 0), s(1, 1, 1, 1, 0)}),
		    g("Vertical: Cropped Game + Cam", {1}, {3, 2}, {s(0, 0, 1, 1, 0), s(0, 1, 1, 1, 0)}),
		    g("Vertical: Three Stacked", {1}, {1, 1, 1}, {s(0, 0), s(0, 1), s(0, 2)}),
		    g("Vertical: Top / Bottom Split", {1}, {1, 1}, {s(0, 0, 1, 1, 0), s(0, 1, 1, 1, 0)}),
		    g("Vertical: 2x2 Grid", {1, 1}, {1, 1},
		      {s(0, 0, 1, 1, 0), s(1, 0, 1, 1, 0), s(0, 1, 1, 1, 0), s(1, 1, 1, 1, 0)}),
		    f("Vertical: Cam + Game PiP", {s(0, 0, 1, 1, 0), s(0.05, 0.06, 0.9, 0.3)}, 0),
		    f("Vertical: Game + Cam PiP", {s(0, 0, 1, 1, 0), s(0.05, 0.06, 0.42, 0.24, 0)}, 0),
		    g("Vertical: Cam + Game + Chat", {1}, {1, 1, 1}, {s(0, 1), s(0, 0, 1, 1, 0), s(0, 2, 1, 1, 0)}),
		    g("Vertical: Game + Three Cams", {1, 1, 1}, {1, 2},
		      {s(0, 0, 3, 1), s(0, 1, 1, 1, 0), s(1, 1, 1, 1, 0), s(2, 1, 1, 1, 0)}),
		    g("Vertical: 3x3 Grid", {1, 1, 1}, {1, 1, 1}, cells(3, 3, 0)),
		    f("Vertical: Duet + PiP", {s(0, 0, 1, 0.5, 0), s(0, 0.5, 1, 0.5, 0), s(0.3, 0.42, 0.4, 0.16)}),
		    f("Vertical: Game + Floating Cam", {s(0, 0, 1, 1, 0), s(0.25, 0.55, 0.5, 0.18)}, 0),
	    },
	    Portrait);
	add("Square",
	    {
		    g("Square: 2x2 Grid", {1, 1}, {1, 1}, cells(2, 2, 0)),
		    g("Square: Main + Strip", {1, 1, 1}, {3, 1},
		      {s(0, 0, 3, 1, 0), s(0, 1, 1, 1, 0), s(1, 1, 1, 1, 0), s(2, 1, 1, 1, 0)}),
	    },
	    AnyOrient);
	add("Ultrawide",
	    {
		    g("Ultrawide: Three Panels", {1, 1, 1}, {1}, cells(3, 1, 0)),
		    g("Ultrawide: Game + Side Columns", {1, 5, 1}, {1}, {s(1, 0), s(0, 0, 1, 1, 0), s(2, 0, 1, 1, 0)}),
	    });
	add("Starting Soon / BRB",
	    {
		    f("Starting Soon", {s(0.3, 0.2, 0.4, 0.45), in(s(0.35, 0.7, 0.3, 0.12, 0))}, 0),
		    f("Be Right Back", {s(0, 0, 1, 1, 0), in(s(0.2, 0.35, 0.6, 0.3, 0))}, 0),
	    });
	// Default Spectrum looks (only used when Spectrum is installed).
	const QHash<QString, QString> looks{{"Side by Side", "Rounded"},
					    {"2x2 Grid", "Rounded"},
					    {"Interview", "Card"},
					    {"Talk Show", "Card"},
					    {"Picture in Picture", "Rounded + Border"},
					    {"Screen + Facecam", "Rounded + Border"},
					    {"Versus", "Neon"},
					    {"Team vs Team (2v2)", "Neon"}};
	for (Layout &L : v)
		L.style = looks.value(L.name);
	return v;
}

static QString configPath()
{
	char *p = obs_module_config_path("layouts.json");
	const QString s = QString::fromUtf8(p);
	bfree(p);
	return s;
}

QVector<Layout> readLayoutFile(const QString &path)
{
	QVector<Layout> v;
	QFile f(path);
	if (f.open(QIODevice::ReadOnly))
		for (const QJsonValue x : QJsonDocument::fromJson(f.readAll()).array())
			v += Layout::fromJson(x.toObject());
	return v;
}

bool writeLayoutFile(const QString &path, const QVector<Layout> &list)
{
	QJsonArray a;
	for (const auto &L : list)
		a += L.toJson();
	QDir().mkpath(QFileInfo(path).path());
	QFile f(path);
	return f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(a).toJson()) >= 0;
}

QVector<Layout> &layouts()
{
	static QVector<Layout> list = [] {
		auto v = readLayoutFile(configPath());
		return v.isEmpty() ? builtinLayouts() : v;
	}();
	return list;
}

void saveLayouts()
{
	writeLayoutFile(configPath(), layouts());
}
