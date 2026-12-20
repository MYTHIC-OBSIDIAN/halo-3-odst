// Single source of truth for the current PC release version and its launch MOTD popup card.
// Shown once per version on interactive main-menu launch (set ODST_SHOW_UPDATE_TOAST=1 to preview again,
// or 0 to suppress).
#pragma once

#define PORT_RELEASE_VERSION "v0.3.1"
#define PORT_RELEASE_MOTD_HEADER "HALO 3: ODST"
#define PORT_RELEASE_MOTD_SUBTITLE "WHAT'S NEW IN v0.3.1"

typedef struct {
    const char *heading;
    const char *detail;
} port_release_note_item;

static const port_release_note_item k_port_release_notes[] = {
    { "Smarter Squadmates",
      "Buck, Mickey, and Dare now navigate skybridges, elevators, and moving platforms properly across the campaign." },
    { "Door Visibility & Lighting",
      "Restored door visibility portals and lightprobe bindings across campaign and Firefight." },
};
