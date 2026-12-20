#include <QCoreApplication>
#include "edit.h"
#include "fdsdocument.h"
#include <QRegularExpression>
#include <QTextCursor>
#include <algorithm>
#include <cmath>

namespace {
const QStringList matl{"DENSITY","CONDUCTIVITY","SPECIFIC_HEAT","EMISSIVITY"};
const QStringList surf{"RGB","TRANSPARENCY","MATL_ID","THICKNESS","HRRPUA","TAU_Q","RAMP_Q"};

QString quote(QString id) { return "'" + id.replace("'","''") + "'"; }
QVariantMap fail(QString msg) { return {{"error",msg}}; }
struct Patch { qsizetype start,end; QString text; };

bool valid(const QString &key, QString v)
{
    if (key=="RGB") {
        const auto parts=v.split(',');
        if (parts.size()!=3) return false;
        static const QRegularExpression byte(R"(^\d{1,3}$)");
        for (const auto &p : parts)
            if (!byte.match(p.trimmed()).hasMatch() || p.toInt()>255) return false;
        return true;
    }
    static const QRegularExpression number(R"(^[+-]?(?:\d+\.?\d*|\.\d+)(?:[eEdD][+-]?\d+)?$)");
    if (!number.match(v).hasMatch()) return false;
    bool ok;
    const auto n=v.replace('D','E',Qt::CaseInsensitive).toDouble(&ok);
    if (!ok || !std::isfinite(n)) return false;
    if (key=="EMISSIVITY" || key=="TRANSPARENCY") return n>=0 && n<=1;
    return key=="TAU_Q" || (key=="HRRPUA" ? n>=0 : n>0);
}

// A form only changes simple literals. Reject arrays, inline expressions
// and multiple assignments instead of replacing their source text.
bool patchField(const QString &src, const Fds::Record &r, const QString &key,
                const QString &value, bool collapse, QList<Patch> &edits, QStringList &extra)
{
    QList<Fds::Assignment> fields;
    for (const auto &a : r.assignments) {
        if (a.key.startsWith(key+"(")) return false;
        if (a.key==key) fields.append(a);
    }
    if (fields.isEmpty()) {
        extra << key+"="+value;
        return true;
    }
    if (fields.size()>1 && (!collapse || key!="RGB")) return false;
    static const QRegularExpression literal(R"re(^(\s*)('(?:[^'\n]|'')*'|"(?:[^"\n]|"")*"|[+\-.\dEeDd]+(?:\s*,\s*[+\-.\dEeDd]+)*)([ \t]*,?)(?:\s|![^\n]*)*$)re");
    for (const auto &a : std::as_const(fields)) {
        const auto raw=src.mid(a.value,a.end-a.value);
        const auto m=literal.match(raw);
        if (!m.hasMatch()) return false;
        const auto old=m.captured(2);
        if (key=="MATL_ID" || key=="RAMP_Q" || key=="SURF_ID") {
            if (!old.startsWith("'") && !old.startsWith('"')) return false;
        } else if (old.count(',')!=(key=="RGB"?2:0)) return false;
        if (a.start!=fields.last().start) {
            auto end=a.value+m.capturedEnd(3);
            while (end<a.end && (src[end]==' ' || src[end]=='\t')) ++end;
            edits.append({a.start,end,{}});
        } else {
            edits.append({a.value+m.capturedStart(2),a.value+m.capturedEnd(2),value});
        }
    }
    return true;
}

void appendFields(const Fds::Record &r, const QStringList &extra, QList<Patch> &edits)
{
    if (extra.isEmpty()) return;
    // Insert after the namelist name, before any trailing comments.
    const auto at=r.start+1+r.kind.size();
    edits.append({at,at," "+extra.join(", ")+", "});
}
}

QVariantMap Edit::materials(const QTextDocument &doc,int cursor)
{
    const auto source=doc.toPlainText();
    const auto parsed=Fds::parse(source);
    QVariantList entries;
    QStringList materials,ramps;
    QString selected;
    int index=0, object=-1;
    QString objectName;
    QHash<QString,int> uses;
    for (const auto &r : parsed.records) {
        if (r.kind=="RAMP") ramps << r.fields.value("ID");
        if (r.kind=="MATL") materials << r.fields.value("ID");
        if (r.kind!="VENT" && r.kind!="OBST") continue;
        for (const auto &ref : r.references)
            if (ref.key.startsWith("SURF_ID")) ++uses[ref.id];
        if (r.start<=cursor && cursor<r.end && !r.fields.contains("SURF_IDS") && !r.fields.contains("SURF_ID6")) {
            object=r.start;
            objectName=r.kind+" "+r.fields.value("ID")+" · L"+QString::number(r.line);
            selected=r.fields.value("SURF_ID");
        }
    }
    for (const auto &r : parsed.records) {
        if (r.kind!="SURF" && r.kind!="MATL") continue;
        const auto id=r.fields.value("ID");
        QVariantMap values;
        for (const auto &key : (r.kind=="MATL"?matl:surf))
            if (r.fields.contains(key)) values.insert(key,r.fields.value(key));
        QStringList rgb;
        for (const auto &a : r.assignments)
            if (a.key=="RGB") rgb << source.mid(a.value,a.end-a.value).section('!',0,0).trimmed().remove(QRegularExpression(",$"));
        if ((r.start<=cursor && cursor<r.end) || (r.kind=="SURF" && !selected.isEmpty() && selected==id))
            index=entries.size();
        entries.append(QVariantMap{{"kind",r.kind},{"id",id},{"start",r.start},{"line",r.line},
            {"values",values},{"rgb",rgb},{"uses",uses.value(id)}});
    }
    ramps.removeDuplicates();
    materials.removeDuplicates();
    return {{"entries",entries},{"index",index},{"revision",doc.revision()},{"materials",materials},
            {"ramps",ramps},{"object",object},{"objectName",objectName}};
}

QVariantMap Edit::saveMaterial(QTextDocument &doc,const QVariantMap &req)
{
    if (req.value("revision",-1).toInt()!=doc.revision()) return fail(QCoreApplication::translate("Model","Document changed. Reopen the form."));
    const auto source=doc.toPlainText();
    const auto parsed=Fds::parse(source);
    const auto kind=req.value("kind").toString();
    if (kind!="MATL" && kind!="SURF") return fail(QCoreApplication::translate("Model","Unknown definition."));
    const auto start=req.value("start",-2).toInt();
    const auto assign=req.value("object",-1).toInt();
    auto id=req.value("id").toString().trimmed();
    const bool collapse=req.value("collapse").toBool();
    const Fds::Record *record=nullptr,*object=nullptr;
    auto insertion=source.size();
    int matches=0;
    for (const auto &r : parsed.records) {
        if (r.start==start && r.kind==kind) record=&r;
        if (r.start==assign && (r.kind=="VENT" || r.kind=="OBST")) object=&r;
        if (r.kind==kind && r.fields.value("ID")==id) ++matches;
        if (r.kind=="TAIL") insertion=r.start;
    }
    if (start!=-1 && (!record || record->fields.value("ID")!=id)) return fail(QCoreApplication::translate("Model","Invalid selection."));
    static const QRegularExpression control(R"([\x00-\x1f])");
    if (id.isEmpty() || id.contains(control) || (!record && matches)) return fail(QCoreApplication::translate("Model","Provide a unique, non-empty ID."));
    if (!record && parsed.incomplete) return fail(QCoreApplication::translate("Model","Close incomplete records before adding definitions."));
    QList<Patch> edits;
    QStringList extra;
    auto values=req.value("values").toMap();
    if (collapse && record && record->fields.contains("RGB") && !values.contains("RGB"))
        values.insert("RGB",record->fields.value("RGB"));
    for (auto it=values.cbegin();it!=values.cend();++it) {
        const auto key=it.key();
        auto v=it.value().toString().trimmed();
        if (!(kind=="SURF"?surf:matl).contains(key)) return fail(QCoreApplication::translate("Model","Unsupported field: %1").arg(key));
        if (v.isEmpty()) return fail(QCoreApplication::translate("Model","To remove %1, edit the source.").arg(key));
        if (key=="MATL_ID" || key=="RAMP_Q") {
            const QString target=key=="MATL_ID"?"MATL":"RAMP";
            if (std::none_of(parsed.records.begin(),parsed.records.end(),[&](const auto &r){
                return r.kind==target && r.fields.value("ID")==v;
            })) return fail(QCoreApplication::translate("Model","Unknown %1 ID.").arg(target));
            v=quote(v);
        } else if (!valid(key,v)) return fail(QCoreApplication::translate("Model","Invalid value for %1. Check units and range.").arg(key));
        if (!record) extra << key+"="+v;
        else if (!patchField(source,*record,key,v,collapse,edits,extra))
            return fail(QCoreApplication::translate("Model","Repeated or complex %1. Use the text editor or confirm RGB cleanup.").arg(key));
    }
    if (assign>=0) {
        if (!object || kind!="SURF" || matches>1) return fail(QCoreApplication::translate("Model","Select a unique surface and a single OBST or VENT."));
        for (const auto &a : object->assignments)
            if (a.key!="SURF_ID") return fail(QCoreApplication::translate("Model","Edit multi-face surfaces in the source."));
        QStringList add;
        if (!patchField(source,*object,"SURF_ID",quote(id),false,edits,add)) return fail(QCoreApplication::translate("Model","Complex SURF_ID. Use the source."));
        appendFields(*object,add,edits);
    }
    qsizetype focus=start;
    if (record) appendFields(*record,extra,edits);
    else {
        const QString prefix=insertion && source[insertion-1]!='\n'?"\n":"";
        focus=insertion+prefix.size();
        const auto tail=extra.isEmpty()?QString():", "+extra.join(", ");
        edits.append({insertion,insertion,prefix+"&"+kind+" ID="+quote(id)+tail+" /\n"});
    }
    if (edits.isEmpty()) return fail(QCoreApplication::translate("Model","No changes to apply."));
    std::sort(edits.begin(),edits.end(),[](const auto &a,const auto &b){return a.start>b.start;});
    QTextCursor c(&doc);
    c.beginEditBlock();
    for (const auto &e : std::as_const(edits)) {
        if (e.start<start || (!record && e.start<insertion)) focus+=e.text.size()-(e.end-e.start);
        c.setPosition(e.start);
        c.setPosition(e.end,QTextCursor::KeepAnchor);
        c.insertText(e.text);
    }
    c.endEditBlock();
    return {{"start",focus}};
}
