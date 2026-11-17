#pragma once

class WebServer;

// The /api/leo endpoints behind the phone page (src/network/html/LeoPage.html),
// served while File Transfer is running.
//   GET  /api/leo        the list, in the order the reader shows it
//   POST /api/leo/add    text[, due=YYYY-MM-DD][, pin=1]: appends to the inbox
//   POST /api/leo/done   text, due, done=1|0: checks a task off or reopens it
//   POST /api/leo/clock  epoch=<Unix seconds>: sets the reader's clock from
//                        the phone, which is the only time source on the
//                        reader's own hotspot
namespace leoweb {

void handleList(WebServer& server);
void handleAdd(WebServer& server);
void handleDone(WebServer& server);
void handleClock(WebServer& server);

}  // namespace leoweb
