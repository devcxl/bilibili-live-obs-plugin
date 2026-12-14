#include <QtTest/QtTest>
#include <QTemporaryDir>
#include <obs-module.h>

#include "auth-service.h"
#include "bilibili-api.h"
#include "config-manager.h"

class TestAuthService : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void cleanupTestCase();
    void testSaveUserDataAcceptsStringNextExp();
    void testSaveUserDataRejectsNonNumericString();
private:
    QTemporaryDir *config_dir_ = nullptr;
};

void TestAuthService::initTestCase()
{
    config_dir_ = new QTemporaryDir();
    QVERIFY(config_dir_->isValid());
    qputenv("BILIBILI_LIVE_OBS_CONFIG_HOME", config_dir_->path().toUtf8());
}

void TestAuthService::cleanupTestCase()
{
    qunsetenv("BILIBILI_LIVE_OBS_CONFIG_HOME");
    delete config_dir_;
    config_dir_ = nullptr;
}

void TestAuthService::testSaveUserDataAcceptsStringNextExp()
{
    ConfigManager cfg;
    BilibiliApi api;
    SessionState state;
    UserService user(&api, &cfg, &state);

    // 真实接口字段：level_info.next_exp 是字符串，money 是浮点数
    const json full_data = json::parse(R"({
        "uname": "TestUser",
        "face": "https://example.com/face.jpg",
        "level_info": {
            "current_level": 5,
            "current_exp": 28736,
            "next_exp": "28800"
        },
        "money": 1821.1,
        "wallet": {"bcoin_balance": 12},
        "stat": {
            "following": 166,
            "follower": 221,
            "dynamic_count": 7
        }
    })");

    json saved;
    try {
        saved = user.save_user_data(
            "391497933", full_data, "SESSDATA=test", "21780799", "csrf_token");
    } catch (const std::exception &e) {
        QFAIL(e.what());
    }

    QCOMPARE(saved.value("uname", std::string()), std::string("TestUser"));
    QCOMPARE(saved.value("level", 0), 5);
    QCOMPARE(saved.value("current_exp", 0), 28736);
    QCOMPARE(saved.value("next_exp", 0), 28800);
    QCOMPARE(saved.value("money", 0), 1821);
    QCOMPARE(saved.value("bcoin", 0), 12);
    QCOMPARE(saved.value("following", 0), 166);
    QCOMPARE(saved.value("follower", 0), 221);
    QCOMPARE(saved.value("dynamic_count", 0), 7);
}

void TestAuthService::testSaveUserDataRejectsNonNumericString()
{
    ConfigManager cfg;
    BilibiliApi api;
    SessionState state;
    UserService user(&api, &cfg, &state);

    const json full_data = json::parse(R"({
        "level_info": {
            "current_level": 6,
            "current_exp": 28800,
            "next_exp": "-"
        }
    })");

    json saved;
    try {
        saved = user.save_user_data(
            "391497933", full_data, "SESSDATA=test", "21780799", "csrf_token");
    } catch (const std::exception &e) {
        QFAIL(e.what());
    }

    QCOMPARE(saved.value("level", 0), 6);
    QCOMPARE(saved.value("next_exp", 0), 0);
}

QTEST_GUILESS_MAIN(TestAuthService)
#include "test_auth_service.moc"
