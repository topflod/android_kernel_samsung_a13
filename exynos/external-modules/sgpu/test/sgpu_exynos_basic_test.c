// SPDX-License-Identifier: GPL-2.0

#include <kunit/test.h>
#include <kunit/visibility.h>
#include <linux/device.h>
#include "../sgpu/sgpu_utilization.h"

MODULE_IMPORT_NS(EXPORTED_FOR_KUNIT_TESTING);

static int sgpu_test_suite_init(struct kunit_suite *suite)
{
    return 0;
}

static int sgpu_test_init(struct kunit *test)
{
    return 0;
}

static void sgpu_utilization_init_test(struct kunit *test)
{
    struct utilization_data *udata = kunit_kzalloc(test, sizeof(struct utilization_data), GFP_KERNEL);
    sgpu_utilization_init(udata);

    KUNIT_ASSERT_EQ(test, udata->active, 0);
    KUNIT_ASSERT_EQ(test, udata->cu_active, 0);
    KUNIT_ASSERT_EQ(test, udata->utilization_src[0].id, SGPU_DVFS_SRC_JIFFIES);
    KUNIT_ASSERT_STREQ(test, udata->utilization_src[0].name, "jiffies");
    KUNIT_ASSERT_FALSE(test, udata->utilization_src[0].hw_source_valid);
}

static struct kunit_case sgpu_test_cases[] = {
    KUNIT_CASE(sgpu_utilization_init_test),
    {}
};

static struct kunit_suite sgpu_exynos_test_suite = {
    .name = "sgpu_exynos",
    .init = sgpu_test_init,
    .suite_init = sgpu_test_suite_init,
    .test_cases = sgpu_test_cases,
};

kunit_test_suites(&sgpu_exynos_test_suite);

MODULE_LICENSE("GPL");
