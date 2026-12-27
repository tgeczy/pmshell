/********************************************************************

   wfrecycle.h

   Delete puts files in the Recycle Bin, Shift+Delete does not.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

// The command has come: with Shift held down it is to delete for good.
VOID RecycleAsked(VOID);

// Its dialog comes up; one that deletes for good says so in its title.
VOID RecycleNameDialog(HWND hDlg);

/*
 * Puts the files that the dialog has listed in the Recycle Bin. FALSE when
 * it is not for this to do: they are to be deleted for good, as File
 * Manager always did.
 */
BOOL RecycleFiles(HWND hDlg, LPTSTR pszFiles);
