#include "Local.h"
#include "OAuth.h"
#include <QCoreApplication>
#include <QSharedMemory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QEventLoop>
#include <QJsonDocument>
#include <cstdio>

namespace {
using Json=QJsonObject;
QNetworkRequest eaRequest(const QUrl &url) {
    QNetworkRequest request(url);
    request.setTransferTimeout(30000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    return request;
}

struct Response {
    int status;
    Json body;
};

Response fetch(QNetworkAccessManager &network,QNetworkRequest request,const QByteArray &body={}) {
#ifdef GAMEBOX_EA_FIXTURE
    if (!body.isEmpty()) {
        if (!body.contains("code=fixture-ok") || !body.contains("code_verifier=")) return {400,{}};
        return {200,Json{{"access_token","test-session"}}};
    }
    if (request.rawHeader("Authorization")!="Bearer test-session") return {401,{}};
    const auto vars=QUrlQuery(request.url()).queryItemValue("variables",QUrl::FullyDecoded);
    const auto cursor=QJsonDocument::fromJson(vars.toUtf8()).object()["next"].toString();
    if (cursor!="0" && cursor!="1") return {400,{}};
    Json item{{"originOfferId","EA:"+cursor},{"product",Json{{"name","Example "+cursor}}}};
    Json list{{"items",QJsonArray{item}},{"next",cursor=="0"?QJsonValue("1"):QJsonValue(QJsonValue::Null)}};
    Json me{{"id","fixture-account"},{"ownedGameProducts",list}};
    return {200,Json{{"data",Json{{"me",me}}}}};
#else
    auto *response=body.isEmpty()?network.get(request):network.post(request,body);
    QEventLoop loop;
    QObject::connect(response,&QNetworkReply::finished,&loop,&QEventLoop::quit);
    loop.exec();
    const int status=response->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    Json data;
    if (!response->error() && status>=200 && status<300)
        data=QJsonDocument::fromJson(response->readAll()).object();
    delete response;
    return {status,data};
#endif
}

QNetworkRequest pageRequest(const QString &cursor,const QByteArray &token) {
    QJsonObject vars{{"next",cursor},{"limit",500},{"isMac",false},{"addFieldsToPreloadGames",true},{"locale","en"},
        {"type",QJsonArray{"DIGITAL_FULL_GAME","PACKAGED_FULL_GAME"}},{"entitlementEnabled",true},
        {"platforms",QJsonArray{"PC"}},{"storefronts",QJsonArray{"EA","STEAM","EPIC"}},
        {"ownershipMethods",QJsonArray{"UNKNOWN","ASSOCIATION","PURCHASE","REDEMPTION","GIFT_RECEIPT","ENTITLEMENT_GRANT","DIRECT_ENTITLEMENT","PRE_ORDER_PURCHASE","VAULT","XGP_VAULT","STEAM","STEAM_VAULT","STEAM_SUBSCRIPTION","EPIC","EPIC_VAULT","EPIC_SUBSCRIPTION"}}};
    QJsonObject ext{{"persistedQuery",QJsonObject{{"version",1},{"sha256Hash","779f1cd1355699752e20c0b3877847f4e3010ef5de131c248e98f8eff84f0718"}}}};
    QUrl url("https://service-aggregation-layer.juno.ea.com/graphql");
    QUrlQuery q; q.addQueryItem("operationName","getPreloadedOwnedGames");
    q.addQueryItem("variables",QString::fromUtf8(QJsonDocument(vars).toJson(QJsonDocument::Compact)));
    q.addQueryItem("extensions",QString::fromUtf8(QJsonDocument(ext).toJson(QJsonDocument::Compact))); url.setQuery(q);
    auto request=eaRequest(url); request.setRawHeader("Authorization","Bearer "+token);
    return request;
}

Json library(QNetworkAccessManager &network,const QByteArray &token) {
    QString cursor="0",account;
    QSet<QString> cursors;
    QJsonArray games;
    while (!cursors.contains(cursor)) {
        cursors.insert(cursor);
        const auto response=fetch(network,pageRequest(cursor,token));
        if (response.status==401) return {{"expired",true}};
        const auto root=response.body;
        const auto me=root["data"].toObject()["me"].toObject(), list=me["ownedGameProducts"].toObject();
        const auto id=me["id"].toString();
        if (!root["errors"].toArray().isEmpty() || id.isEmpty() || id=="local" ||
            (!account.isEmpty() && account!=id) || !list["items"].isArray() || !list.contains("next"))
            return {{"failure","library"}};
        account=id;
        for (const auto &item:list["items"].toArray()) {
            const auto game=item.toObject();
            const auto offer=game["originOfferId"].toString(), name=game["product"].toObject()["name"].toString();
            if (offer.isEmpty() || name.isEmpty()) return {{"failure","incomplete"}};
            games.append(Json{{"app_id",offer},{"external_uid",offer},{"name",name}});
        }
        if (list["next"].isNull()) return {{"account",account},{"games",games}};
        cursor=list["next"].toString();
        if (cursor.isEmpty()) break;
    }
    return {{"failure","pagination"}};
}

void send(Json message) {
    message["jsonrpc"]="2.0";
    const auto line=QJsonDocument(message).toJson(QJsonDocument::Compact)+'\n';
    fwrite(line.constData(),1,line.size(),stdout);
    fflush(stdout);
}
}

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    setvbuf(stdin,nullptr,_IONBF,0);
    char line[65536];
    if (!fgets(line,sizeof(line),stdin)) return 1;
    const auto rpc=QJsonDocument::fromJson(line).object();
    const auto id=rpc.value("id");
    const auto method=rpc["method"].toString();
    const auto params=rpc["params"].toObject();
    auto reply=[id](Json result) { send({{"id",id},{"result",result}}); return 0; };
    auto error=[id](int code,QString message) {
        send({{"id",id},{"error",Json{{"code",code},{"message",message}}}});
        return 1;
    };
    if (rpc["jsonrpc"]!="2.0" || !id.isDouble()) return error(-32600,"Invalid request");
    if (method=="initialize") return reply({{"apiVersion",1},{"platform","ea"}});
    if (method=="getInstalledGames") return reply(Ea::scan(params["folders"].toArray().toVariantList()));
    if (method=="openClient") return Ea::openClient()?reply({}):error(-32001,"EA app unavailable");
    if (method=="install" || method=="launch") {
        const auto offer=params["gameId"].toString();
        if (!Ea::validOffer(offer)) return error(-32602,"Invalid offer");
        QUrl url("origin2://game/launch/");
        QUrlQuery query;
        query.addQueryItem("offerIds",offer);
        if (method=="install") query.addQueryItem("autoDownload","1");
        url.setQuery(query);
        return reply({{"url",url.toString()}});
    }
    if (method!="authenticate" && method!="getLibrary" && method!="logout")
        return error(-32601,"Unsupported method");
    // The host owns a unique memory segment for this login, never a token file.
    const auto key=params["session"].toString();
    if (!QRegularExpression(R"(\Agamebox-ea-[0-9a-f]{32}\z)").match(key).hasMatch())
        return error(-32602,"Missing session");
    QSharedMemory memory(key);
    if (!memory.attach() || memory.size()<65536) return error(-32002,"Session unavailable");
    auto bytes=static_cast<char*>(memory.data());
    if (method=="logout") {
        memset(bytes,0,65536);
        return reply({{"account",""}});
    }
    QCoreApplication::addLibraryPath(QDir(app.applicationDirPath()+"/../..").absolutePath());
    QNetworkAccessManager network;
    if (method=="authenticate") {
        const auto client=params["clientId"].toString(),code=params["code"].toString();
        const auto verifier=params["verifier"].toString().toLatin1();
        if (client.isEmpty() || code.isEmpty() || !QRegularExpression(R"(\A[A-Za-z0-9_-]{43,128}\z)").match(QString::fromLatin1(verifier)).hasMatch())
            return error(-32602,"Invalid authentication request");
        auto request=eaRequest(QUrl("https://accounts.ea.com/connect/token"));
        request.setHeader(QNetworkRequest::ContentTypeHeader,"application/x-www-form-urlencoded");
        QByteArray body="grant_type=authorization_code&client_id="+QUrl::toPercentEncoding(client)
            +"&redirect_uri="+QUrl::toPercentEncoding(Ea::redirect)+"&code_verifier="+verifier+"&code="+QUrl::toPercentEncoding(code);
        const auto token=fetch(network,request,body).body["access_token"].toString().toLatin1();
        if (token.isEmpty() || token.size()>=65536) return error(-32003,"Login failed");
        memset(bytes,0,65536);
        memcpy(bytes,token.constData(),token.size());
        return reply({{"connected",true}});
    }
    const QByteArray token(bytes,strnlen(bytes,65536));
    if (token.isEmpty()) return error(-32004,"Sign in required");
    const auto result=library(network,token);
    if (result["expired"].toBool()) memset(bytes,0,65536);
    return reply(result);
}
