#pragma once

class GfxRenderer;

// The sleep screen while Leo has open tasks: the first move, Today, and as
// much of Later as fits. E-ink keeps it visible with the reader asleep.
namespace leosleep {

// Draws the sleep screen into the frame buffer: the list, or, when nothing is
// open or the list cannot be read, Leo's plain screen (the masthead, the note,
// the pill). Always returns true; the bool is kept for the caller's fallback.
bool draw(GfxRenderer& renderer);

// Keeps the frame just shown, so waking can change only its status pill.
// Call after the sleep screen has been displayed.
void saveFrame(GfxRenderer& renderer);

// On waking: puts the saved sleep frame back as the panel's baseline and
// changes its pill to "Booting..." with a differential refresh, so nothing
// else on the screen moves. Returns false, showing nothing, when there is no
// saved frame (the sleep screen was not Leo's, or the file is damaged).
bool showBooting(GfxRenderer& renderer);

// On a cold start: Leo's own boot screen in place of the CrossPoint splash.
// The list with "Booting" in its pill, or the masthead and the pill when
// nothing is open. A clean refresh, since the panel may show anything.
void showBootScreen(GfxRenderer& renderer);

}  // namespace leosleep
