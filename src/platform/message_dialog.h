#pragma once

// The system's message dialog (sceMsgDialog, psp2/message_dialog.h) for notices the player must read, in the language
// of the system (M6 step 6.2: the damaged-save notice; plan section 20 "System dialogs for errors"). <psp2/...> stays
// in message_dialog.cpp (layering rule 8).
//
// The dialog is drawn by the system into the frame buffer at the end of a frame: while MessageDialogRunning() is true
// the CALLER must keep presenting frames with the common-dialog update on (vglSwapBuffers(GL_TRUE), the renderer's
// boot_renderer::PresentDialogFrame). Main thread only (SCE_COMMON_DIALOG_ERROR_ILLEGAL_CALLER_THREAD otherwise).

namespace platform {

// Opens a dialog with an OK button and `utf8` (at most 511 bytes) as the text. Returns the system's status
// (>= 0 on success, a negative error code otherwise: the caller logs it and goes on without the notice).
int MessageDialogShow(const char *utf8);
// True while the dialog is open. Ends the dialog (sceMsgDialogTerm) when the player has pressed OK; false from then on.
bool MessageDialogRunning();

} // namespace platform
