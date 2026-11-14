#pragma once

class GfxRenderer;

// Draws Home's book title and author on exactly their Home pixels into a
// cleared portrait framebuffer, leaving cover and menu areas blank (the sleep
// screen). Kept apart from HomeLayout.h so callers need no FreeInkUI headers.
// Returns false if the UI host cannot be allocated.
bool drawHomeTitleScreen(GfxRenderer& renderer);
