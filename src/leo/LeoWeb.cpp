#include "LeoWeb.h"

#include <ArduinoJson.h>
#include <LeoTodo.h>
#include <Logging.h>
#include <WebServer.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "LeoStore.h"

namespace leoweb {

namespace {
const char* sectionKey(const leo::Section section) {
  switch (section) {
    case leo::Section::FirstMove:
      return "first";
    case leo::Section::Today:
      return "today";
    case leo::Section::Later:
      return "later";
    case leo::Section::Done:
      return "done";
  }
  return "later";
}

const char* statusKey(const leostore::Status status) {
  switch (status) {
    case leostore::Status::Ok:
      return "ok";
    case leostore::Status::ReadOnly:
      return "readonly";
    case leostore::Status::Unreadable:
      return "unreadable";
  }
  return "unreadable";
}
}  // namespace

void handleList(WebServer& server) {
  std::vector<leo::Task> tasks;
  // open() also merges the inbox, so a task added a moment ago is listed.
  uint32_t rev = 0;
  const leostore::Status status = leostore::open(tasks, rev);
  const leo::Day today = leostore::today();
  leo::View view;
  leo::buildView(tasks, today, view);

  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "");

  char date[11];
  leo::formatIsoDate(today, date, sizeof(date));
  String head = "{\"status\":\"";
  head += statusKey(status);
  head += "\",\"today\":\"";
  head += date;
  head += "\",\"tasks\":[";
  server.sendContent(head);

  // One task per chunk: the whole list never sits in memory as JSON.
  String chunk;
  for (size_t row = 0; row < view.order.size(); ++row) {
    const leo::Task& task = tasks[view.order[row]];
    JsonDocument doc;
    doc["text"] = task.text.c_str();
    leo::formatIsoDate(task.due, date, sizeof(date));
    doc["due"] = date;
    char label[16];
    leo::formatDueLabel(task.due, today, label, sizeof(label));
    doc["label"] = label;
    doc["section"] = sectionKey(leo::sectionOfRow(view, static_cast<int>(row)));
    doc["done"] = task.done;
    doc["pinned"] = task.pinned;
    chunk = row == 0 ? "" : ",";
    serializeJson(doc, chunk);
    server.sendContent(chunk);
  }
  server.sendContent("]}");
  server.sendContent("");
}

void handleAdd(WebServer& server) {
  std::string text = leo::sanitizeText(server.arg("text").c_str());
  if (text.empty()) {
    server.send(400, "text/plain", "Nothing to add");
    return;
  }
  const String due = server.arg("due");
  if (!due.isEmpty()) {
    if (leo::parseIsoDate(due.c_str(), due.length()) == leo::NO_DATE) {
      server.send(400, "text/plain", "Bad date");
      return;
    }
    text += " @";
    text += due.c_str();
  }
  if (server.arg("pin") == "1") text += " !";

  if (!leostore::appendInbox(text)) {
    LOG_ERR("LEO", "Could not append to the inbox");
    server.send(500, "text/plain", "Could not save. Check the SD card.");
    return;
  }
  server.send(200, "text/plain", "ok");
}

void handleDone(WebServer& server) {
  const std::string text = leo::sanitizeText(server.arg("text").c_str());
  const String dueArg = server.arg("due");
  const leo::Day due = dueArg.isEmpty() ? leo::NO_DATE : leo::parseIsoDate(dueArg.c_str(), dueArg.length());
  const bool done = server.arg("done") == "1";
  if (text.empty() || (!dueArg.isEmpty() && due == leo::NO_DATE)) {
    server.send(400, "text/plain", "Bad request");
    return;
  }

  std::vector<leo::Task> tasks;
  uint32_t rev = 0;
  if (leostore::open(tasks, rev) != leostore::Status::Ok) {
    server.send(409, "text/plain", "The list cannot be changed right now");
    return;
  }
  for (leo::Task& task : tasks) {
    if (task.deleted || task.done == done || task.due != due || task.text != text) continue;
    leo::setDone(task, done, leostore::today());
    if (done) task.pinned = false;
    if (!leostore::save(tasks, rev)) {
      server.send(500, "text/plain", "Could not save. Check the SD card.");
      return;
    }
    server.send(200, "text/plain", "ok");
    return;
  }
  // Already in the asked-for state (a repeated tap), or gone: nothing to do.
  server.send(200, "text/plain", "ok");
}

void handleClock(WebServer& server) {
  char* end = nullptr;
  const String arg = server.arg("epoch");
  const long long epoch = strtoll(arg.c_str(), &end, 10);
  if (arg.isEmpty() || *end != '\0' || !leostore::setClock(epoch)) {
    server.send(400, "text/plain", "Bad time");
    return;
  }
  server.send(200, "text/plain", "ok");
}

}  // namespace leoweb
