/**
 * @file test_main.cpp
 * @brief GoogleTest unit and output verification suite for PasswordGuard.
 */
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include "passwordguard/Utils.hpp"
#include "passwordguard/Policies.hpp"
#include "passwordguard/Observer.hpp"
#include "passwordguard/ReportAdapter.hpp"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

// RAII helper to capture std::cout output cleanly during tests
class CoutCapture {
public:
    CoutCapture() : m_old_buf(std::cout.rdbuf(m_buffer.rdbuf())) {}
    ~CoutCapture() { std::cout.rdbuf(m_old_buf); }

    CoutCapture(const CoutCapture&) = delete;
    CoutCapture& operator=(const CoutCapture&) = delete;

    std::string str() const { return m_buffer.str(); }

private:
    std::ostringstream m_buffer;
    std::streambuf* m_old_buf;
};

} // namespace

TEST(UtilsTest, ComputesMinAndMaxExtents) {
    std::vector<int> v{{ 1, 1, 2, 6, -2, 3, 5, 5 }};
    auto e = tk::extents(v);
    EXPECT_EQ(e, (std::array<int, 2>{{ -2, 6 }}));

    std::vector<std::size_t> w{{ 1, 1, 2, 6, 2, 3, 5, 5 }};
    auto f = tk::extents(w);
    EXPECT_EQ(f, (std::array<std::size_t, 2>{{ 1, 6 }}));
}

TEST(UtilsTest, ThrowsOnEmptyVector) {
    std::vector<int> empty_vec;
    EXPECT_THROW(tk::extents(empty_vec), std::invalid_argument);
}

TEST(PoliciesTest, BasicLengthPolicyValidation) {
    auto basic = passwordguard::PolicyFactory::createPolicy("basic");
    EXPECT_FALSE(basic->isValid(""));
    EXPECT_FALSE(basic->isValid("12345"));
    EXPECT_TRUE(basic->isValid("123456"));
}

TEST(PoliciesTest, PinCodePolicyValidation) {
    auto pin = passwordguard::PolicyFactory::createPolicy("pin");
    EXPECT_TRUE(pin->isValid("1234"));
    EXPECT_FALSE(pin->isValid("123a"));
    EXPECT_FALSE(pin->isValid("12345"));
}

TEST(PoliciesTest, StrictAdminPolicyValidation) {
    auto strict = passwordguard::PolicyFactory::createPolicy("strict");
    EXPECT_FALSE(strict->isValid("short1A"));
    EXPECT_FALSE(strict->isValid("alllowercase1"));
    EXPECT_FALSE(strict->isValid("NoDigitsHere"));
    EXPECT_TRUE(strict->isValid("ValidPass1"));
}

TEST(PoliciesTest, FactoryExceptionHandling) {
    EXPECT_NO_THROW(passwordguard::PolicyFactory::createPolicy("strict"));
    EXPECT_THROW(passwordguard::PolicyFactory::createPolicy("unknown_policy"), std::invalid_argument);
}

TEST(ObserverOutputTest, MasksPasswordStrings) {
    EXPECT_EQ(passwordguard::ConsoleAuditObserver::maskPassword("a"), "*");
    EXPECT_EQ(passwordguard::ConsoleAuditObserver::maskPassword("ab"), "**");
    EXPECT_EQ(passwordguard::ConsoleAuditObserver::maskPassword("Admin2026"), "Ad*******");
}

TEST(ObserverOutputTest, VerifiesExactConsoleOutputAndCounts) {
    auto policy = passwordguard::PolicyFactory::createPolicy("strict");
    passwordguard::PasswordEvaluator evaluator(*policy);
    passwordguard::ConsoleAuditObserver observer(true);
    evaluator.attachObserver(&observer);

    std::string captured_output;
    {
        CoutCapture capture;
        evaluator.evaluate("Admin2026");
        evaluator.evaluate("weak");
        captured_output = capture.str();
    }

    const std::string expected_output =
        "  [PASS] Password: \"Ad*******\" (length: 9)\n"
        "  [FAIL] Password: \"we**\" (length: 4)\n";

    EXPECT_EQ(captured_output, expected_output);
    EXPECT_EQ(observer.passedCount(), 1);
    EXPECT_EQ(observer.failedCount(), 1);
}

TEST(JsonAdapterOutputTest, VerifiesGeneratedJsonFileAndRoundTrip) {
    const std::string report_path = "gtest_audit_output.json";
    std::remove(report_path.c_str());

    passwordguard::AuditSummary out_sum{"PinCodePolicy (4 digits)", 2, 1, 4, 4};
    passwordguard::JsonReportAdapter adapter;
    EXPECT_NO_THROW(adapter.exportReport(report_path, out_sum));

    // Verify the exact generated JSON document structure and values
    std::ifstream in_file(report_path);
    ASSERT_TRUE(in_file.is_open());
    nlohmann::json generated_json;
    in_file >> generated_json;
    in_file.close();

    EXPECT_EQ(generated_json["policy_used"], "PinCodePolicy (4 digits)");
    EXPECT_EQ(generated_json["total_checked"], 3);
    EXPECT_EQ(generated_json["passed"], 2);
    EXPECT_EQ(generated_json["failed"], 1);
    EXPECT_EQ(generated_json["min_password_length"], 4);
    EXPECT_EQ(generated_json["max_password_length"], 4);

    // Verify round-trip parsing back into AuditSummary
    auto in_sum = passwordguard::JsonReportAdapter::readReport(report_path);
    EXPECT_EQ(in_sum.policy_name, "PinCodePolicy (4 digits)");
    EXPECT_EQ(in_sum.passed, 2);
    EXPECT_EQ(in_sum.failed, 1);
    EXPECT_EQ(in_sum.min_length, 4);
    EXPECT_EQ(in_sum.max_length, 4);

    std::remove(report_path.c_str());
}

TEST(JsonAdapterOutputTest, ThrowsWhenReadingMissingReportFile) {
    EXPECT_THROW(
        passwordguard::JsonReportAdapter::readReport("non_existent_report_12345.json"),
        std::runtime_error
    );
}
