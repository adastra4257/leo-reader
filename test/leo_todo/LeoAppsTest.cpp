#include <gtest/gtest.h>

#include "LeoApps.h"

using namespace leo;

TEST(LeoApps, ReadsASheet) {
  AppSheet sheet;
  parseSheet(
      "# Scope dial-in\n> .308, 168 gr, zeroed at 100 yd\n\n## Elevation\n300 yd = 4.8 MOA up\n  19 clicks\n"
      "400 yd = 8.1 MOA up\n## Wind, 10 mph full value\n300 yd = 2.1 MOA\nHold into the wind\n",
      "scope", sheet);
  EXPECT_EQ(sheet.title, "Scope dial-in");
  EXPECT_EQ(sheet.about, ".308, 168 gr, zeroed at 100 yd");
  ASSERT_EQ(sheet.rows.size(), 4u);
  EXPECT_EQ(sheet.rows[0].section, "Elevation");
  EXPECT_EQ(sheet.rows[0].text, "300 yd");
  EXPECT_EQ(sheet.rows[0].value, "4.8 MOA up");
  EXPECT_EQ(sheet.rows[0].detail, "19 clicks");
  EXPECT_EQ(sheet.rows[1].section, "");
  EXPECT_EQ(sheet.rows[2].section, "Wind, 10 mph full value");
  EXPECT_EQ(sheet.rows[3].text, "Hold into the wind");
  EXPECT_EQ(sheet.rows[3].value, "");
}

TEST(LeoApps, ASheetWithNoTitleTakesItsFileName) {
  AppSheet sheet;
  parseSheet("Pour the slab = Thu\n", "jobs", sheet);
  EXPECT_EQ(sheet.title, "jobs");
  std::string title, about, icon;
  parseSheetHead("> Three jobs open\n@ plan\n# Jobs\nrow\n", "jobs", title, about, icon);
  EXPECT_EQ(icon, "plan");
  EXPECT_EQ(title, "Jobs");
  EXPECT_EQ(about, "Three jobs open");
}

TEST(LeoApps, KeepsToItsRowLimit) {
  std::string text = "# Long\n";
  for (int i = 0; i < 200; ++i) text += "row\n";
  AppSheet sheet;
  parseSheet(text, "long", sheet);
  EXPECT_EQ(sheet.rows.size(), MAX_APP_ROWS);
}

TEST(LeoApps, FindsTheAppsBlockAfterTheList) {
  const std::string head = "leo-sync 1\nrev 4\ntime 1797800000\nnote\ntasks 1\n- [ ] apps 3 ^abcde\nend\n";
  EXPECT_EQ(findApps(head).state, AppsBlock::Absent);
  const FoundApps none = findApps(head + "apps 0\nendapps\n");
  EXPECT_EQ(none.state, AppsBlock::Ok);
  EXPECT_TRUE(none.apps.empty());
  const std::string block = "apps 2\napp scope 2\n# Scope\r\n300 yd = 19 clicks\napp jobs 1\n# Jobs\nendapps\n";
  const std::string reply = head + block + "after\n";
  const FoundApps found = findApps(reply);
  EXPECT_EQ(found.state, AppsBlock::Ok);
  ASSERT_EQ(found.apps.size(), 2u);
  EXPECT_EQ(found.apps[0].id, "scope");
  EXPECT_EQ(reply.substr(found.apps[0].text.at, found.apps[0].text.size), "# Scope\r\n300 yd = 19 clicks\n");
  EXPECT_EQ(reply.substr(found.apps[1].text.at, found.apps[1].text.size), "# Jobs\n");
  EXPECT_EQ(reply.substr(found.block.at, found.block.size), block);
}

TEST(LeoApps, ABlockCutShortOrMisnamedIsRefused) {
  const std::string head = "leo-sync 1\nrev 4\ntime 1\nnote\ntasks 0\nend\n";
  for (const char* block :
       {"apps 1\napp scope 3\n# Scope\n", "apps 1\napp scope 1\n# Scope\n", "apps 1\napp ../x 1\n# X\nendapps\n",
        "apps 1\napp scope\n# X\nendapps\n", "apps 2\napp scope 1\n# X\nendapps\n", "apps 99\nendapps\n"}) {
    const FoundApps found = findApps(head + block);
    EXPECT_EQ(found.state, AppsBlock::Broken) << block;
    EXPECT_TRUE(found.apps.empty());
  }
  EXPECT_FALSE(validAppId("Scope"));
  EXPECT_FALSE(validAppId(""));
  EXPECT_TRUE(validAppId("job-plan-2"));
}
