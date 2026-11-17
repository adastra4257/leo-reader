// Prints how the reader's code reads and orders a list, for comparison with
// the server's Python implementation (Leo/tests/test_differential.py).
//   LeoDump <file> <YYYY-MM-DD | ->
#include <fstream>
#include <iostream>
#include <sstream>

#include "LeoRoutine.h"
#include "LeoTodo.h"
#include "LeoTrain.h"

int main(int argc, char** argv) {
  if (argc != 3) return 2;
  std::ifstream in(argv[1], std::ios::binary);
  std::stringstream buffer;
  buffer << in.rdbuf();
  if (std::string(argv[2]) == "routine") {
    // LeoDump <reply> routine: the routine as the reader reads it and writes it back.
    leo::Routine routine;
    if (!leo::parseRoutine(buffer.str(), routine)) {
      std::cout << "rejected\n";
      return 0;
    }
    std::cout << leo::serializeRoutine(routine);
    for (leo::RoutinePart& part : routine.parts) {
      for (leo::RoutineItem& item : part.items) item.done = true;
    }
    std::cout << leo::routineLogLines(routine);
    return 0;
  }
  if (std::string(argv[2]) == "train") {
    // LeoDump <reply> train: the training program as the reader reads it.
    leo::Program program;
    if (!leo::parseProgram(buffer.str(), program)) {
      std::cout << "rejected\n";
      return 0;
    }
    std::cout << "next " << program.next << " week " << program.week << " goal " << program.goal << "\n";
    for (const leo::Session& session : program.sessions) {
      std::cout << "[" << session.name << "]\n";
      leo::Progress all;
      leo::parseProgress("", 0, session.exercises.size(), all);
      all.done.assign(session.exercises.size(), true);
      all.day = leo::daysFromCivil(2026, 11, 16);
      for (const leo::Exercise& exercise : session.exercises) {
        std::cout << exercise.name << " | " << exercise.target << " | " << exercise.load << "\n";
      }
      std::cout << "log " << leo::logLine(session, all) << "\n";
    }
    return 0;
  }
  if (std::string(argv[2]) == "sync") {
    // LeoDump <reply> sync: how the reader reads the server's answer.
    leo::SyncReply reply;
    if (!leo::parseSyncReply(buffer.str(), reply)) {
      std::cout << "rejected\n";
      return 0;
    }
    std::cout << "rev " << reply.rev << "\ntime " << reply.time << "\nnote " << reply.note << "\n";
    std::cout << leo::serializeFile(reply.tasks, reply.rev);
    return 0;
  }
  const std::string todayArg = argv[2];
  const leo::Day today = todayArg == "-" ? leo::NO_DATE : leo::parseIsoDate(todayArg.c_str(), todayArg.size());

  std::vector<leo::Task> tasks;
  uint32_t rev = 0;
  const bool complete = leo::parseFile(buffer.str(), tasks, &rev);
  std::cout << "complete " << (complete ? 1 : 0) << "\n";
  std::cout << leo::serializeFile(tasks, rev);
  leo::View view;
  leo::buildView(tasks, today, view);
  std::cout << "view " << view.todayCount << " " << view.laterCount << " " << view.doneCount << "\n";
  for (size_t row = 0; row < view.order.size(); ++row) {
    char label[16];
    leo::formatDueLabel(tasks[view.order[row]].due, today, label, sizeof(label));
    std::cout << view.order[row] << " " << leo::sectionName(leo::sectionOfRow(view, static_cast<int>(row))) << " ["
              << label << "]\n";
  }
  return 0;
}
