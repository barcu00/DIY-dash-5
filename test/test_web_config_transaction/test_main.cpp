#include <unity.h>

#include "settings/web_config_transaction.h"

namespace {
class FakeStore final : public WebConfigTransactionStore {
public:
    bool saveCustom(const CustomCanProfile& value) override {
        ++custom_writes;
        custom = value;
        has_custom = true;
        return custom_ok;
    }
    bool eraseCustom() override {
        ++custom_erases;
        has_custom = false;
        return rollback_ok;
    }
    bool saveLogging(const LogSettings& value) override {
        ++logging_writes;
        logging = value;
        has_logging = true;
        return logging_writes == 1U ? logging_ok : rollback_ok;
    }
    bool eraseLogging() override {
        ++logging_erases;
        has_logging = false;
        return rollback_ok;
    }
    bool saveConfig(const AppConfig& value) override {
        ++config_writes;
        config = value;
        return config_writes == 1U ? config_ok : rollback_ok;
    }

    bool custom_ok = true;
    bool logging_ok = true;
    bool config_ok = true;
    bool rollback_ok = true;
    bool has_custom = false;
    bool has_logging = false;
    unsigned custom_writes = 0U;
    unsigned custom_erases = 0U;
    unsigned logging_writes = 0U;
    unsigned logging_erases = 0U;
    unsigned config_writes = 0U;
    CustomCanProfile custom{};
    LogSettings logging{};
    AppConfig config{};
};
}

void test_success_commits_each_changed_store_once() {
    FakeStore store;
    AppConfig candidate = AppConfig::defaults();
    LogSettings next_logging{};
    next_logging.auto_start = true;
    CustomCanProfile next_custom{};
    WebConfigRollbackState previous{};

    const WebConfigTransactionResult result = commitWebConfigTransaction(
        store, candidate, next_logging, &next_custom, previous);

    TEST_ASSERT_TRUE(result.saved);
    TEST_ASSERT_TRUE(result.rollback_complete);
    TEST_ASSERT_EQUAL_UINT(1U, store.custom_writes);
    TEST_ASSERT_EQUAL_UINT(1U, store.logging_writes);
    TEST_ASSERT_EQUAL_UINT(1U, store.config_writes);
    TEST_ASSERT_EQUAL_UINT(0U, store.custom_erases);
    TEST_ASSERT_EQUAL_UINT(0U, store.logging_erases);
}

void test_config_failure_restores_previous_logging_and_custom() {
    FakeStore store;
    store.config_ok = false;
    AppConfig candidate = AppConfig::defaults();
    LogSettings next_logging{};
    next_logging.auto_start = true;
    CustomCanProfile next_custom{};
    WebConfigRollbackState previous{};
    previous.has_custom = true;
    previous.custom.name[0] = 'O';
    previous.has_logging = true;
    previous.logging.auto_start = false;
    previous.config.brightness_percent = 77U;

    const WebConfigTransactionResult result = commitWebConfigTransaction(
        store, candidate, next_logging, &next_custom, previous);

    TEST_ASSERT_FALSE(result.saved);
    TEST_ASSERT_TRUE(result.rollback_complete);
    TEST_ASSERT_EQUAL_UINT(2U, store.custom_writes);
    TEST_ASSERT_EQUAL_UINT(2U, store.logging_writes);
    TEST_ASSERT_EQUAL_UINT(2U, store.config_writes);
    TEST_ASSERT_TRUE(store.has_custom);
    TEST_ASSERT_EQUAL_CHAR('O', store.custom.name[0]);
    TEST_ASSERT_FALSE(store.logging.auto_start);
    TEST_ASSERT_EQUAL_UINT8(77U, store.config.brightness_percent);
}

void test_failure_removes_new_records_when_no_previous_record_existed() {
    FakeStore store;
    store.logging_ok = false;
    AppConfig candidate = AppConfig::defaults();
    LogSettings next_logging{};
    CustomCanProfile next_custom{};
    WebConfigRollbackState previous{};

    const WebConfigTransactionResult result = commitWebConfigTransaction(
        store, candidate, next_logging, &next_custom, previous);

    TEST_ASSERT_FALSE(result.saved);
    TEST_ASSERT_TRUE(result.rollback_complete);
    TEST_ASSERT_EQUAL_UINT(1U, store.custom_erases);
    TEST_ASSERT_EQUAL_UINT(0U, store.config_writes);
}

void test_rollback_failure_is_reported() {
    FakeStore store;
    store.config_ok = false;
    store.rollback_ok = false;
    AppConfig candidate = AppConfig::defaults();
    LogSettings next_logging{};
    CustomCanProfile next_custom{};
    WebConfigRollbackState previous{};

    const WebConfigTransactionResult result = commitWebConfigTransaction(
        store, candidate, next_logging, &next_custom, previous);

    TEST_ASSERT_FALSE(result.saved);
    TEST_ASSERT_FALSE(result.rollback_complete);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_success_commits_each_changed_store_once);
    RUN_TEST(test_config_failure_restores_previous_logging_and_custom);
    RUN_TEST(test_failure_removes_new_records_when_no_previous_record_existed);
    RUN_TEST(test_rollback_failure_is_reported);
    return UNITY_END();
}
