// The notes in a sync reply (lib/Leo/LeoNotes.h). The app's
// ReaderNotesTests.swift writes the same lines.
#include <LeoNotes.h>
#include <gtest/gtest.h>

using leo::NotesBlock;

namespace {
const std::string HEAD = "leo-sync 1\nrev 2\ntime 0\nnote \ntasks 1\n- [ ] notes 1 ab ^k\nend\n";
const std::string PLAN = "# Plan\n> Dec 22\n= First\n. Read it\n- one\no two\nx three\n";
}  // namespace

TEST(LeoNotes, ReadsEachKindOfLine) {
  leo::Note note;
  leo::parseNote(PLAN + "? odd\n\nx\n", note);
  EXPECT_EQ(note.title, "Plan");
  EXPECT_EQ(note.about, "Dec 22");
  ASSERT_EQ(note.lines.size(), 5u);
  EXPECT_EQ(note.lines[0].kind, '=');
  EXPECT_EQ(note.lines[4].kind, 'x');
  EXPECT_EQ(note.lines[4].text, "three");
}

TEST(LeoNotes, TheHeadHasTheFirstWordsNotAHeading) {
  std::string title, about, first;
  leo::parseNoteHead(PLAN, title, about, first);
  EXPECT_EQ(title, "Plan");
  EXPECT_EQ(first, "Read it");
  leo::parseNoteHead("", title, about, first);
  EXPECT_EQ(title, "Note");
  EXPECT_EQ(first, "");
}

TEST(LeoNotes, FindsThemAfterTheList) {
  const std::string block = "notes 2 9f3a12bc\nnote 7\n" + PLAN + "note 1\n# B\nendnotes\n";
  const std::string reply = HEAD + block + "apps 0\nendapps\n";
  const leo::FoundNotes found = leo::findNotes(reply);
  ASSERT_EQ(found.state, NotesBlock::Ok);
  EXPECT_EQ(found.key, "9f3a12bc");
  ASSERT_EQ(found.notes.size(), 2u);
  EXPECT_EQ(reply.substr(found.notes[0].at, found.notes[0].size), PLAN);
  EXPECT_EQ(reply.substr(found.notes[1].at, found.notes[1].size), "# B\n");
  EXPECT_EQ(reply.substr(found.block.at, found.block.size), block);
}

TEST(LeoNotes, NoneIsAnAnswerToo) {
  const leo::FoundNotes none = leo::findNotes(HEAD + "notes 0 0\nendnotes\n");
  EXPECT_EQ(none.state, NotesBlock::Ok);
  EXPECT_EQ(none.key, "0");
  EXPECT_TRUE(none.notes.empty());
  EXPECT_EQ(leo::findNotes(HEAD).state, NotesBlock::Absent);
}

TEST(LeoNotes, CutShortOrMalformedIsBroken) {
  const std::string whole = HEAD + "notes 1 ab\nnote 7\n" + PLAN + "endnotes\n";
  for (size_t cut = HEAD.size() + 11; cut < whole.size() - 1; ++cut) {
    const leo::FoundNotes found = leo::findNotes(whole.substr(0, cut));
    EXPECT_EQ(found.state, NotesBlock::Broken) << cut;
    EXPECT_TRUE(found.notes.empty());
  }
  EXPECT_EQ(leo::findNotes(HEAD + "notes 99 ab\nendnotes\n").state, NotesBlock::Broken);
  EXPECT_EQ(leo::findNotes(HEAD + "notes 1 ab\nnote 1\n. " + std::string(9000, 'x') + "\nendnotes\n").state,
            NotesBlock::Broken);
}
