#pragma once
#include <QCryptographicHash>
#include <QUrlQuery>
#include <QUuid>

namespace Ea {
inline const QString redirect=QStringLiteral("http://127.0.0.1:43879/ea/callback");
inline QByteArray nonce() {
    return (QUuid::createUuid().toRfc4122()+QUuid::createUuid().toRfc4122()).toBase64(QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals);
}
inline QUrl loginUrl(const QString &client,const QByteArray &state,const QByteArray &verifier) {
    QUrl login("https://accounts.ea.com/connect/auth");
    QUrlQuery q; q.addQueryItem("client_id",client); q.addQueryItem("response_type","code"); q.addQueryItem("redirect_uri",redirect);
    q.addQueryItem("state",state); q.addQueryItem("code_challenge_method","S256");
    q.addQueryItem("code_challenge",QCryptographicHash::hash(verifier,QCryptographicHash::Sha256).toBase64(QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals));
    login.setQuery(q);
    return login;
}
}
