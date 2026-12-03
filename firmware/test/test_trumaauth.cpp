#include "../trumaauth.hpp"
#include <cstdio>
#include <cstdint>
#include <cstring>

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond, msg) do { \
    g_checks++; \
    if (!(cond)) { \
        g_failures++; \
        std::printf("FAIL [%s:%d] %s\n", __FILE__, __LINE__, msg); \
    } \
} while (0)

static void make_key(uint8_t *out, uint8_t fill) {
    memset(out, fill, trumaauth::KEY_SIZE);
}

void test_unknown_key_has_no_access_by_default() {
    trumaauth::AccessControl acl;
    uint8_t key[32]; make_key(key, 0xAA);
    CHECK(acl.check(key) == trumaauth::AccessLevel::None, "unconfigured ACL denies everyone");
}

void test_admin_key_recognized() {
    trumaauth::AccessControl acl;
    uint8_t admin[32]; make_key(admin, 0x11);
    acl.set_admin(admin);
    CHECK(acl.check(admin) == trumaauth::AccessLevel::Admin, "admin key gets Admin level");
    CHECK(memcmp(acl.admin_pubkey(), admin, 32) == 0, "admin_pubkey() returns the configured key");

    uint8_t other[32]; make_key(other, 0x22);
    CHECK(acl.check(other) == trumaauth::AccessLevel::None, "non-admin, non-user key gets None");
}

void test_add_and_check_user() {
    trumaauth::AccessControl acl;
    uint8_t admin[32]; make_key(admin, 0x11);
    acl.set_admin(admin);

    uint8_t user[32]; make_key(user, 0x33);
    CHECK(acl.add_user(user), "add_user succeeds");
    CHECK(acl.check(user) == trumaauth::AccessLevel::User, "added user gets User level");
    CHECK(acl.user_count() == 1, "user_count reflects the addition");
}

void test_add_user_idempotent() {
    trumaauth::AccessControl acl;
    uint8_t user[32]; make_key(user, 0x44);
    CHECK(acl.add_user(user), "first add succeeds");
    CHECK(acl.add_user(user), "second add of same key also returns true (no-op)");
    CHECK(acl.user_count() == 1, "duplicate add does not grow the list");
}

void test_add_admin_as_user_is_noop() {
    trumaauth::AccessControl acl;
    uint8_t admin[32]; make_key(admin, 0x55);
    acl.set_admin(admin);
    CHECK(acl.add_user(admin), "adding the admin's own key as a 'user' returns true");
    CHECK(acl.user_count() == 0, "admin key is never actually stored in the user list");
    CHECK(acl.check(admin) == trumaauth::AccessLevel::Admin, "admin still reports as Admin, not User");
}

void test_remove_user() {
    trumaauth::AccessControl acl;
    uint8_t user[32]; make_key(user, 0x66);
    acl.add_user(user);
    CHECK(acl.remove_user(user), "remove_user succeeds for a present key");
    CHECK(acl.check(user) == trumaauth::AccessLevel::None, "removed user loses access");
    CHECK(acl.user_count() == 0, "user_count reflects the removal");
}

void test_remove_nonexistent_user_returns_false() {
    trumaauth::AccessControl acl;
    uint8_t user[32]; make_key(user, 0x77);
    CHECK(!acl.remove_user(user), "removing a key that was never added returns false");
}

void test_remove_admin_via_remove_user_is_impossible() {
    // The admin key is never stored in users_[], so attempting to
    // "remove" it via remove_user() must fail (false) and must NOT
    // affect admin status.
    trumaauth::AccessControl acl;
    uint8_t admin[32]; make_key(admin, 0x88);
    acl.set_admin(admin);
    CHECK(!acl.remove_user(admin), "remove_user on the admin key returns false (not stored there)");
    CHECK(acl.check(admin) == trumaauth::AccessLevel::Admin, "admin access is unaffected");
}

void test_max_users_enforced() {
    trumaauth::AccessControl acl;
    for (int i = 0; i < (int)trumaauth::MAX_USERS; i++) {
        uint8_t user[32]; make_key(user, (uint8_t)(0x10 + i));
        CHECK(acl.add_user(user), "adding up to MAX_USERS succeeds");
    }
    uint8_t one_too_many[32]; make_key(one_too_many, 0xFF);
    CHECK(!acl.add_user(one_too_many), "adding beyond MAX_USERS fails");
    CHECK(acl.user_count() == trumaauth::MAX_USERS, "user_count caps at MAX_USERS");
}

void test_remove_middle_user_keeps_others_dense() {
    trumaauth::AccessControl acl;
    uint8_t u1[32]; make_key(u1, 0x01);
    uint8_t u2[32]; make_key(u2, 0x02);
    uint8_t u3[32]; make_key(u3, 0x03);
    acl.add_user(u1);
    acl.add_user(u2);
    acl.add_user(u3);

    CHECK(acl.remove_user(u2), "remove middle user succeeds");
    CHECK(acl.user_count() == 2, "count drops by one");
    CHECK(acl.check(u1) == trumaauth::AccessLevel::User, "u1 still has access");
    CHECK(acl.check(u3) == trumaauth::AccessLevel::User, "u3 still has access after shift");
    CHECK(acl.check(u2) == trumaauth::AccessLevel::None, "u2 no longer has access");
}

int main() {
    test_unknown_key_has_no_access_by_default();
    test_admin_key_recognized();
    test_add_and_check_user();
    test_add_user_idempotent();
    test_add_admin_as_user_is_noop();
    test_remove_user();
    test_remove_nonexistent_user_returns_false();
    test_remove_admin_via_remove_user_is_impossible();
    test_max_users_enforced();
    test_remove_middle_user_keeps_others_dense();

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
