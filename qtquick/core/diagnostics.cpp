#include <QCoreApplication>
#include "fdsdocument.h"
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <array>

namespace {
using Box = std::array<double,6>;

bool bounds(const Fds::Record &r, Box &out)
{
    const bool point = r.kind == "DEVC" && r.fields.contains("XYZ");
    static const QRegularExpression sep("[,\\s]+");
    const auto parts = r.fields.value(point ? "XYZ" : "XB").replace('D','E',Qt::CaseInsensitive)
        .split(sep,Qt::SkipEmptyParts);
    if (parts.size() != (point ? 3 : 6)) return false;
    for (int i=0;i<6;i++) {
        bool ok;
        out[i] = parts[point ? i/2 : i].toDouble(&ok);
        if (!ok || !std::isfinite(out[i]) || std::abs(out[i])>1e15) return false;
        if (i%2 && out[i]<out[i-1]) std::swap(out[i],out[i-1]);
    }
    return true;
}

enum Coverage { Inside, Outside, Partial, Unknown };

// Remove the part covered by each mesh. This also handles planar vents,
// points on shared boundaries and gaps inside the overall bounding box.
Coverage coverage(const Box &object, const QList<Box> &meshes)
{
    QList<Box> remaining{object};
    bool touched = false;
    constexpr double eps = 1e-8;
    int budget = 100000;
    for (const auto &mesh : meshes) {
        QList<Box> next;
        for (auto part : std::as_const(remaining)) {
            if (--budget < 0 || next.size()>4096) return Unknown;
            bool overlaps = true;
            for (int i=0;i<6;i+=2) {
                if (part[i]>mesh[i+1]+eps || part[i+1]<mesh[i]-eps ||
                    (part[i+1]-part[i]>eps && (part[i]>=mesh[i+1] || part[i+1]<=mesh[i])))
                    overlaps = false;
            }
            if (!overlaps) { next.append(part); continue; }
            touched = true;
            for (int i=0;i<6;i+=2) {
                if (part[i]<mesh[i]-eps) {
                    auto slab=part;
                    slab[i+1]=mesh[i];
                    next.append(slab);
                    part[i]=mesh[i];
                }
                if (part[i+1]>mesh[i+1]+eps) {
                    auto slab=part;
                    slab[i]=mesh[i+1];
                    next.append(slab);
                    part[i+1]=mesh[i+1];
                }
            }
        }
        remaining.swap(next);
        if (remaining.isEmpty()) return Inside;
    }
    return touched ? Partial : Outside;
}

// Suggest only a unique near match. Keep the work per unknown ID bounded.
QString suggestion(const QString &id, const QHash<QString,int> &known)
{
    if (known.size()>2000 || id.size()>100) return {};
    QString best;
    const auto text=id.toCaseFolded();
    for (auto it=known.cbegin();it!=known.cend();++it) {
        const auto candidate=it.key().toCaseFolded();
        if (candidate==text) return it.key();
        if (text.size()<3 || qAbs(text.size()-candidate.size())>1) continue;
        int i=0, j=0, edits=0;
        while (i<text.size() && j<candidate.size() && edits<=1) {
            if (text[i]==candidate[j]) { ++i; ++j; continue; }
            ++edits;
            if (text.size()>=candidate.size()) ++i;
            if (text.size()<=candidate.size()) ++j;
        }
        if (edits+text.size()-i+candidate.size()-j==1) {
            if (!best.isEmpty()) return {};
            best=it.key();
        }
    }
    return best;
}

QString target(const QString &key)
{
    const auto name = key.section('(',0,0);
    if (name=="SURF_ID" || name=="SURF_IDS" || name=="SURF_ID6") return "SURF";
    if (name=="MATL_ID") return "MATL";
    if (name=="PROP_ID") return "PROP";
    if (name.startsWith("RAMP_")) return "RAMP";
    return {};
}
}

QList<Fds::Diagnostic> Fds::validateModel(const Document &doc)
{
    static const QSet<QString> builtin{"INERT","OPEN","MIRROR","INTERPOLATED","PERIODIC","HVAC",
        "MASSLESS TRACER","DROPLET","MASSLESS TARGET"};
    static const QSet<QString> unique{"SURF","MATL","PROP","DEVC","MESH","CTRL"};
    static const QSet<QString> geometry{"OBST","HOLE","VENT","DEVC"};
    QHash<QString,QHash<QString,int>> ids;
    QList<Diagnostic> issues;
    QList<Box> meshes;
    bool checkDomain=true;
    for (const auto &r : doc.records) {
        const auto id = r.fields.value("ID");
        if (!id.isEmpty() && (unique.contains(r.kind) || r.kind=="RAMP")) {
            auto &names = ids[r.kind];
            if (!names.contains(id)) names.insert(id,r.line);
            else if (unique.contains(r.kind))
                issues.append({r.line,QCoreApplication::translate("Model","&%1 duplicate ID '%2' (first on line %3)").arg(r.kind,id).arg(names[id]),
                    "Duplicate",QCoreApplication::translate("Model","Check both definitions and update references if you rename one."),r.start,r.end});
        }
        if (r.kind=="MESH") {
            Box b;
            if (r.fields.contains("MULT_ID") || !bounds(r,b) || b[0]==b[1] || b[2]==b[3] || b[4]==b[5])
                checkDomain=false;
            else meshes.append(b);
        }
    }
    QHash<QString,QString> hints;
    for (const auto &r : doc.records) {
        QSet<QString> seen;
        for (const auto &ref : r.references) {
            const auto kind=target(ref.key);
            if (kind.isEmpty() || (kind=="SURF" && builtin.contains(ref.id)) ||
                ids.value(kind).contains(ref.id) || ref.id=="null") continue;
            const auto key=kind+ref.id;
            if (seen.contains(key)) continue;
            seen.insert(key);
            if (!hints.contains(key)) {
                const auto near=suggestion(ref.id,ids.value(kind));
                hints.insert(key,near.isEmpty() ?
                    QCoreApplication::translate("Model","Check spelling and case, or add the missing &%1 definition.").arg(kind) :
                    QCoreApplication::translate("Model","Did you mean '%1'? Check &%2 on line %3.").arg(near,kind).arg(ids.value(kind).value(near)));
            }
            issues.append({ref.line,QCoreApplication::translate("Model","&%1 %2='%3' — no &%4 in this file").arg(r.kind,ref.key,ref.id,kind),
                "Reference",hints.value(key),r.start,r.end});
        }
        if (!checkDomain || meshes.isEmpty() || !geometry.contains(r.kind) || r.fields.contains("MULT_ID")) continue;
        Box b;
        if (!bounds(r,b)) continue;
        const auto result=coverage(b,meshes);
        if (result==Inside) continue;
        const auto name=r.fields.value("ID");
        const auto label="&"+r.kind+(name.isEmpty()?QString():" '"+name+"'");
        issues.append({r.line,label+(result==Outside?QCoreApplication::translate("Model"," outside all MESH regions"):result==Partial?
            QCoreApplication::translate("Model"," partly outside MESH coverage"):QCoreApplication::translate("Model"," — MESH coverage check limit reached")),
            "Domain",QCoreApplication::translate("Model","Check coordinates and gaps between meshes. Some extensions are intentional."),r.start,r.end});
    }
    return issues;
}
