/*
 * RESOURCE.H
 *   Resource identifiers of PMShell.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Icons */
#define IDI_APP                 1
#define IDI_GROUP               2
#define IDI_TRAY                3
#define IDI_NOTES               4
#define IDI_HOME                5
#define IDI_DESKTOP             6
#define IDI_GROUPS              7
#define IDI_DESKS               8
#define IDI_TASKS               9
#define IDI_PLUS                10

/* Pictures of groups, see groupicon.c */
#define IDI_WINDOW              11
#define IDI_TOOLBOX             12
#define IDI_STARTUP             13
#define IDI_DICE                14
#define IDI_CASSETTE            15
#define IDI_BRIEFCASE           16
#define IDI_EAR                 17
#define IDI_GLASS               18
#define IDI_NETWORK             19
#define IDI_MIC                 20
#define IDI_GLOBE               21
#define IDI_LETTER              22
#define IDI_PALETTE             23
#define IDI_STAR                24
#define IDI_WIZARD              25
#define IDI_TELEPHONE           26
#define IDI_FLOPPY              27
#define IDI_GEAR                28
#define IDI_BOOKMARK            29
#define IDI_YOYO                30
#define IDI_LAMP                31
#define IDI_CDCASE              32
#define IDI_NEWSPAPER           33
#define IDI_KEY                 34
#define IDI_CUP                 35
#define IDI_CAMERA              36
#define IDI_NOTE                37

/* Menus and accelerators */
#define IDM_MAIN                100
#define IDM_ITEMMENU            101
#define IDM_GROUPMENU           102
#define IDA_ACCELS              102
#define IDM_SORTMENU            103
#define IDM_TASKMENU            104

/* File menu */
#define IDM_FILE_NEW_GROUP      111
#define IDM_FILE_NEW_ITEM       112
#define IDM_FILE_OPEN           113
#define IDM_FILE_OPENADMIN      114
#define IDM_FILE_MOVE           115
#define IDM_FILE_COPY           116
#define IDM_FILE_DELETE         117
#define IDM_FILE_PROPS          118
#define IDM_FILE_FIND           119
#define IDM_FILE_RUN            120
#define IDM_FILE_REFRESH        121
#define IDM_FILE_EXIT           122
#define IDM_FILE_FILEMANAGER    124
#define IDM_FILE_EXITWINDOWS    125
#define IDM_FILE_RENAME         126     /* the item or, if it is meant, the group */
#define IDM_FILE_RENAMEGROUP    127     /* the current group, whatever is chosen in it */
#define IDM_FILE_DELETEGROUP    128
#define IDM_FILE_DESTROY        129     /* no menu entry: Delete without the Recycle Bin */
#define IDM_FILE_FINDCLOSE      123     /* no menu entry: leaves the search results */

/* Options menu */
#define IDM_FILE_NUMBER         130
#define IDM_FILE_OPENMIN        136
#define IDM_FILE_PASTE          137
#define IDM_FILE_GROUPICON      138
#define IDM_FILE_IMPORT         139
#define IDM_FILE_EXPORT         140
#define IDM_FILE_DESKMENU       165
#define IDM_OPTIONS_MINONRUN    131
#define IDM_OPTIONS_SAVEONEXIT  132
#define IDM_OPTIONS_SAVENOW     133
#define IDM_OPTIONS_SETTINGS    134

/* The menu of the Sort button; these follow each other */
#define IDM_SORT_NAME           161
#define IDM_SORT_VISITS         162
#define IDM_SORT_OWN            163

/* How the groups look, see groupcolor.h */
#define IDM_FILE_GROUPCOLOR     164

/* The order of the items in a group; the first four follow each other, as ITEMS_* in itemorder.h */
#define IDM_ITEMS_NAME          141
#define IDM_ITEMS_NAMEBACK      142
#define IDM_ITEMS_OPENED        143
#define IDM_ITEMS_OWN           144
#define IDM_ITEMS_UP            145
#define IDM_ITEMS_DOWN          146

/* Workspace menu; the workspaces come at its end, one number for each, see workspaces.h */
#define IDM_WORKSPACE_NEW       191
#define IDM_WORKSPACE_GROUPS    192
#define IDM_WORKSPACE_RENAME    193
#define IDM_WORKSPACE_DELETE    194
#define IDM_WORKSPACE_ORDER     195
#define IDM_WORKSPACE_FIRST     201     /* to 210 */

/* The menu of the Task List */
#define IDM_TASK_SWITCH         211
#define IDM_TASK_CLOSE          212
#define IDM_TASK_CASCADE        213
#define IDM_TASK_TILE           214
#define IDM_TASK_BESIDE         215

/* Window menu; the groups come at its end, from CHILDSTART on, see grouporder.h */
#define IDM_WINDOW_CASCADE      151
#define IDM_WINDOW_TILE         152
#define IDM_WINDOW_ARRANGEICONS 153
#define IDM_WINDOW_GROUPS       154
#define IDM_WINDOW_NEXT         155
#define IDM_WINDOW_PREVIOUS     156
#define IDM_WINDOW_NEWDESK      157
#define IDM_WINDOW_CHILDSTART   5000
#define IDM_WINDOW_CHILDEND     14999

/* The "Actions" toolbar */
#define IDM_ACTION_TRAYICONS    181
#define IDM_ACTION_NOTES        182
#define IDM_ACTION_HOME         183
#define IDM_ACTION_DESKTOP      184
#define IDM_ACTION_DESKS        185
#define IDM_ACTION_TASKS        186

/* Help menu */
#define IDM_HELP_KEYS           171
#define IDM_HELP_ABOUT          172
#define IDM_HELP_RESTART        173
#define IDM_HELP_TOPICS         174
#define IDM_HELP_UPDATE         175

/* Position of the Window menu on the menu bar */
#define MENUPOS_WINDOW          2

/* Dialogs */
#define DLG_ASKNAME             200
#define DLG_NEWITEM             201
#define DLG_PICKGROUP           202
#define DLG_EXITWIN             203
#define DLG_SETTINGS            204
#define DLG_TRAY                205
#define DLG_SCREENS             206
#define DLG_UPDATE              207
#define DLG_PLACE               208
#define DLG_NOTES               209
#define DLG_WIFI                210
#define DLG_NEWS                211
#define DLG_KEYS                212
#define DLG_NUMBERS             213
#define DLG_WSGROUPS            214
#define DLG_GROUPICON           215
#define DLG_EXITBUTTONS         216
#define DLG_WSORDER             242
/* The pages of the wizards. 219 to 230 belong to others. */
#define DLG_IMPORT_FROM         231
#define DLG_IMPORT_GROUPS       232
#define DLG_IMPORT_HERE         233
#define DLG_IMPORT_ITEMS        234
#define DLG_IMPORT_READY        235
#define DLG_IMPORT_DONE         236
#define DLG_EXPORT_WHAT         237
#define DLG_EXPORT_GROUPS       238
#define DLG_EXPORT_WHERE        239
#define DLG_EXPORT_READY        240
#define DLG_EXPORT_DONE         241
#define DLG_COLOR               222     /* see colordlg.h */

/* Controls */
#define IDC_GROUPLIST           1000
#define IDC_NAME                1001
#define IDC_COMMAND             1002
#define IDC_BROWSE              1003
#define IDC_GROUPS              1004
#define IDC_GROUPSLABEL         1006
#define IDC_FINDTEXT            1005
#define IDC_EXITCHOICES         1007
#define IDC_MINONRUN            1008
#define IDC_SAVEONEXIT          1009
#define IDC_LOGON_EXPLORER      1010    /* these follow each other */
#define IDC_LOGON_PMSHELL       1011
#define IDC_LOGON_SHELL         1012
#define IDC_TRAYLIST            1013
#define IDC_TRAYMENU            1014
#define IDC_WINKEY              1015
#define IDC_NOTEMINUTES         1016
#define IDC_MENUGROUPS          1019
#define IDC_SORT                1020
#define IDC_ACTIONS             1021
#define IDC_APPS                1022
#define IDC_RENAME              1023
#define IDC_DELETE              1024
#define IDC_NAMELABEL           1025
#define IDC_FOLDERS             1026
#define IDC_EXPLORERSTART       1034    /* these two come and go together */
#define IDC_EXPLORERSTARTLABEL  1035
#define IDC_OWNWINDOWS          1027
#define IDC_MOVEUP              1028
#define IDC_MOVEDOWN            1029
#define IDC_GROUPORDER          1030
#define IDC_PLACE               1033
#define IDC_APPLY               1045
#define IDC_SCREENS             1036
#define IDC_FILEMANSTART        1037    /* as IDC_EXPLORERSTART, for File Manager */
#define IDC_FILEMANSTARTLABEL   1038
#define IDC_STARTFOLDER         1039    /* these are there when a folder is to be chosen */
#define IDC_STARTFOLDERLABEL    1040
#define IDC_STARTBROWSE         1041
#define IDC_UPDATEHOURS         1042
#define IDC_UPDATENOW           1043
#define IDC_UPDATETEXT          1044
#define IDC_FORALL              1046
#define IDC_ADMIN               1047
#define IDC_PLACEFOLDER         1048
#define IDC_PLACEBROWSE         1049
#define IDC_NOTETYPELABEL       1050
#define IDC_NOTETYPE            1051
#define IDC_NOTECHOOSELABEL     1052
#define IDC_NOTECHOOSE          1053
#define IDC_NOTEBUTTON          1054    /* and the four after it */
#define IDC_WIFILIST            1060
#define IDC_WIFIPASSWORDLABEL   1061
#define IDC_WIFIPASSWORD        1062
#define IDC_WIFISHOWIT          1063
#define IDC_WIFISTATUS          1064
#define IDC_WIFIFORGET          1065
#define IDC_WIFILOOK            1066
#define IDC_SETTINGSTABS        1070
#define IDC_GROUPSFIRST         1071    /* the first control of each tab, where it has no other number */
#define IDC_FILESFIRST          1072
#define IDC_SHELLFIRST          1073
#define IDC_LOGONFIRST          1074
#define IDC_NETWORK             1075
#define IDC_NOTESOUND           1076
#define IDC_DESKKEYS            1077
#define IDC_DESKSMOST           1078
#define IDC_DESKKEYSLABEL       1079
#define IDC_BACKGROUNDAPPS      1084
#define IDC_NUMBERS             1080
#define IDC_NUMBERSLABEL        1081
#define IDC_NUMBERFREE          1082    /* no button: the Delete key */
#define IDC_ALTTAB              1083
#define IDC_VOLUME              1085
#define IDC_STARTGROUPS         1086
#define IDC_WORKFOLDER          1087
#define IDC_ITEMKEY             1088
#define IDC_RUNMINIMIZED        1089
#define IDC_ITEMICON            1090
#define IDC_CHANGEICON          1091
#define IDC_WSGROUPS            1092
#define IDC_WSALL               1093
#define IDC_WSNONE              1094
#define IDC_ICONLIST            1095
#define IDC_BROWSEPHOTO         1230
#define IDC_WORKSPACES          1096
#define IDC_MINIMIZED           1097
#define IDC_MINIMIZEDPREVIOUS   1098
#define IDC_MINIMIZEDNEXT       1099
#define IDC_ICONS               1100
#define IDC_ICONSPREVIOUS       1101
#define IDC_ICONSNEXT           1102
#define IDC_EXITLOOK            1103
#define IDC_EXITBUTTON          1104    /* and the seven after it, see exitbuttons.h */
#define IDC_EXITFLAG            1231
#define IDC_EXITTITLE           1232
#define IDC_WSORDER             1233
#define IDC_IMPORT_GROUPS       1120
#define IDC_IMPORT_ITEMS        1121
#define IDC_IMPORT_ALL          1122
#define IDC_IMPORT_LETTERSLABEL 1123
#define IDC_IMPORT_LETTERS      1124
#define IDC_IMPORT_FROM         1125
#define IDC_IMPORT_TO           1126
#define IDC_IMPORT_REPLACE      1127
#define IDC_IMPORT_STATUS       1128
#define IDC_IMPORT_FROMFILES    1129
#define IDC_IMPORT_FROMREG      1130
#define IDC_IMPORT_FROMFOLDER   1131
#define IDC_WIZ_HEAD            1132
#define IDC_WIZ_PICTURE         1133
#define IDC_WIZ_TEXT            1134
#define IDC_IMPORT_GROUP        1135
#define IDC_IMPORT_MAKENEW      1136
#define IDC_IMPORT_ADD          1137
#define IDC_EXPORT_FORPMSHELL   1138
#define IDC_EXPORT_FORNT        1139
#define IDC_EXPORT_FOR31        1140
#define IDC_EXPORT_GROUPS       1141
#define IDC_EXPORT_ALL          1142
#define IDC_EXPORT_NONE         1143
#define IDC_EXPORT_FOLDER       1144
#define IDC_EXPORT_BROWSE       1145
#define IDC_EXPORT_ONEFILE      1146
#define IDC_EXPORT_MANYFILES    1147
#define IDC_EXPORT_OPEN         1148
#define IDC_EXPORT_FILES        1149

/* How the groups look: on F3, and choosing a colour */
#define IDC_ICONSIZE            1160
#define IDC_BACKDROP            1161
#define IDC_BACKCOLOR           1162
#define IDC_BACKPICTURELABEL    1163    /* these three are there when a picture is chosen, in place of the colour */
#define IDC_BACKPICTURE         1164
#define IDC_BACKBROWSE          1165
#define IDC_COLORLIST           1166
#define IDC_OTHERCOLOR          1167

/* Find, with the settings of Windows: IDC 1220 to 1249, IDS 520 to 559 */
#define IDC_FINDIN              1220

/* Timers of the frame */
#define IDT_FINDSTATUS          1
#define IDT_APPWATCH            2
#define IDT_FINDLATER           3
#define IDT_FINDFREE            24

/* Strings */
#define IDS_APPTITLE            1
#define IDS_MAINGROUP           2
#define IDS_RESULTSTITLE        3
#define IDS_FINDLABEL           4
#define IDS_FINDNAME            5
#define IDS_FINDCUE             6
#define IDS_MOVETITLE           7
#define IDS_COPYTITLE           8
#define IDS_ABOUT               10
#define IDS_BROWSEFILTER        11
#define IDS_ICONNAME            12
#define IDS_FINDSTATUS          13
#define IDS_FINDNOMATCH         14
#define IDS_GROUPSTITLE         15
#define IDS_GROUPSLABEL         16
#define IDS_GROUPCURRENT        17
#define IDS_GROUPOPEN           18
#define IDS_GROUPMINIMIZED      19
#define IDS_GROUPSBUTTON        31
#define IDS_NOITEM              20
#define IDS_NOGROUP             21
#define IDS_NOOTHERGROUP        22
#define IDS_BADNAME             23
#define IDS_NOCOMMAND           24
#define IDS_GROUPEXISTS         25
#define IDS_ITEMEXISTS          26
#define IDS_CREATEFAIL          27
#define IDS_CONFIRMDELETE       28
#define IDS_FINDEMPTY           29
#define IDS_FINDNONE            30
#define IDS_EXITFAIL            32
#define IDS_LOGONFAIL           33
#define IDS_CRASHED             138
#define IDS_CRASHEDAGAIN        139
#define IDS_SHELLCONFIRM        34
#define IDS_SHELLFALLBACK       36
#define IDS_SHELLDRIVE          37
#define IDS_EXITITEM            38
#define IDS_KEYS                40
#define IDS_EXITWINDOWS         49
#define IDS_EXIT_SHUTDOWN       50
#define IDS_EXIT_RESTART        51
#define IDS_EXIT_SIGNOUT        52
#define IDS_EXIT_LOCK           53
#define IDS_EXIT_SLEEP          54
#define IDS_EXIT_HIBERNATE      55
#define IDS_SWITCHERNAME        56
#define IDS_NOTESTITLE          57
#define IDS_NONOTES             59
#define IDS_NEWGROUPTITLE       60
#define IDS_RENAMEGROUPTITLE    61
#define IDS_GROUPFIXED          62
#define IDS_GROUPHOLDS          63
#define IDS_GROUPFAIL           64
#define IDS_DELETEGROUP         65
#define IDS_DELETESHARED        66
#define IDS_GROUPNAMED          67
#define IDS_HELPTITLE           68
#define IDS_WINKEYHELD          69
#define IDS_WINKEYOTHER         70
#define IDS_SAVEFAIL            71
#define IDS_ACTIONSNAME         72
#define IDS_ACTION_TRAYICONS    73
#define IDS_ACTION_NOTES        74
#define IDS_ACTION_HOME         75
#define IDS_KEYSHELD            78
#define IDS_KEY_RUN             79
#define IDS_KEY_FILEMANAGER     80
#define IDS_KEY_TRAYICONS       81
#define IDS_KEY_TRAYNOTES       82
#define IDS_KEY_PMSHELL         83
#define IDS_KEY_SETTINGS        84
#define IDS_KEY_SWITCH          85
#define IDS_KEY_SWITCHBACK      86
#define IDS_KEY_SWITCHSTAY      87
#define IDS_APPSGROUP           88
#define IDS_APPSFIXED           89
#define IDS_APPFAIL             90
#define IDS_RENAMEITEMTITLE     91
#define IDS_ITEMNAMELABEL       92
#define IDS_DESTROYITEM         93
#define IDS_DESTROYGROUP        94
#define IDS_DESTROYSHARED       95
#define IDS_KEY_WINX            96
#define IDS_WINX_NAME           97
#define IDS_WINX_APPS           98
#define IDS_WINX_SETTINGS       99
#define IDS_WINX_FILEMANAGER    100
#define IDS_WINX_TERMINAL       101
#define IDS_WINX_TERMINALADMIN  102
#define IDS_WINX_ADMIN          103
#define IDS_WINX_LEAVE          104
#define IDS_FOLDERS_FILEMANAGER 105     /* these follow each other */
#define IDS_FOLDERS_EXPLORER    106
#define IDS_DESKTOP             107
#define IDS_KEY_DESKTOP         108
#define IDS_WORKSPACE           109
#define IDS_PLACE               110
#define IDS_PLACEFIRST          111
#define IDS_PLACEFIXED          112
#define IDS_VOLUME              115
#define IDS_VOLUME_PERCENT      116
#define IDS_VOLUME_MUTED        117
#define IDS_VOLUME_NODEVICE     118
#define IDS_KEY_SCREENS         119
#define IDS_SCREENS_FIRST       120     /* these four follow each other, as in screens.h */
#define IDS_SCREENS_SAME        121
#define IDS_SCREENS_WIDER       122
#define IDS_SCREENS_SECOND      123
#define IDS_SCREENSFAIL         124
#define IDS_STATUS_VOLUME       125
#define IDS_STATUS_MUTED        126
#define IDS_STATUS_NETWORK      127
#define IDS_STATUS_LOCAL        128
#define IDS_STATUS_NONETWORK    129
#define IDS_STATUS_CONNECTED    130
#define IDS_STATUS_BATTERY      131
#define IDS_STATUS_CHARGING     132
#define IDS_STATUS_PLUGGEDIN    133
#define IDS_STATUS_LEFT         134
#define IDS_ATTENTION           135
#define IDS_STATUS_NOSOUND      136
#define IDS_STATUS_DRIVES       140
#define IDS_DRIVECAME           141
#define IDS_DRIVEGONE           142
#define IDS_KEYBOARD            143
#define IDS_EMPTYGROUP          137
#define IDS_DICTATION           144
#define IDS_DICT_LISTENING      145
#define IDS_DICT_STOPPED        146
#define IDS_DICT_FAILED         147
#define IDS_DICT_NOCONNECTION   148
#define IDS_DICT_NOMICROPHONE   149
#define IDS_DICT_NOTEXTFIELD    150
#define IDS_DICT_NOTALLOWED     151
#define IDS_DICT_NOLANGUAGE     152
#define IDS_DICT_NONE           153
#define IDS_STATUS_TOUCH        154
#define IDS_PANEL_EMOJI         155
#define IDS_PANEL_CLIPBOARD     156
#define IDS_ONEMOMENT           157
#define IDS_CLIPBOARD_OFF       158
#define IDS_CLIPBOARD_NOSERVICE 159
#define IDS_PANEL_FAILED        160
#define IDS_DICT_MICROPHONEOFF  161
#define IDS_WINKEY_NOTHING      162
#define IDS_WINKEY_PROGRAMS     163
#define IDS_WINKEY_FIND         164
#define IDS_FMSTART_DRIVES      165
#define IDS_FMSTART_LAST        166
#define IDS_FMSTART_USERFOLDER  167
#define IDS_FMSTART_FOLDER      168
#define IDS_NOSTARTFOLDER       169
#define IDS_CHOOSESTARTFOLDER   170
#define IDS_GROUPUNREAD         171
#define IDS_UPDATE_NEWS         172
#define IDS_UPDATE_DONE         173
#define IDS_UPDATE_LOOKING      174
#define IDS_UPDATE_GETTING      175
#define IDS_UPDATE_NONE         176
#define IDS_UPDATE_ASK          177
#define IDS_UPDATE_NOTREACHED   178
#define IDS_UPDATE_TOOOLD       179
#define IDS_UPDATE_DAMAGED      180
#define IDS_UPDATE_NOTWRITTEN   181
#define IDS_UPDATE_INUSE        182
#define IDS_UPDATE_HALFWAY      184
#define IDS_UPDATE_NOTSTARTED   185
#define IDS_UPDATE_BACK         183
#define IDS_GROUPSWORD          186
#define IDS_LIST_GROUP          187
#define IDS_LIST_FOLDER         188
#define IDS_LIST_RESULTS        189
#define IDS_START_THISPC        190     /* these follow each other, in the order of EXPLORER_ in settings.h */
#define IDS_START_USERFOLDER    191
#define IDS_START_FOLDER        192
#define IDS_ORDER_NAME          193     /* these follow each other, in the order of GROUPS_ in grouporder.h */
#define IDS_ORDER_VISITS        194
#define IDS_ORDER_OWN           195
#define IDS_FORALLFAIL          196
#define IDS_PLACEFAIL           197
#define IDS_PLACENOTFORALL      198
#define IDS_CHOOSEPLACE         199
#define IDS_SHELLCONFIRMALL     200
#define IDS_NOTADMIN            201
#define IDS_ADMINFAIL           202
#define IDS_ADMINCONFIRM        203
#define IDS_TOAST_SNOOZE        204
#define IDS_TOAST_DISMISS       205
#define IDS_NOTE_TYPE           206
#define IDS_NOTE_CHOOSE         207
#define IDS_NOTE_BUTTON         208
#define IDS_NOTE_BUTTONS        209
#define IDS_WIFI_PASSWORD       210
#define IDS_WIFI_NEWPASSWORD    211
#define IDS_WIFI_JOIN           212
#define IDS_WIFI_LEAVE          213
#define IDS_WIFI_ALLOW          214
#define IDS_WIFI_ISJOINED       215
#define IDS_WIFI_ISKNOWN        216
#define IDS_WIFI_ISOPEN         217
#define IDS_WIFI_ISWORK         218
#define IDS_WIFI_ISLOCKED       219
#define IDS_WIFI_NONE           220
#define IDS_WIFI_DENIED         221
#define IDS_WIFI_LOOKING        222
#define IDS_WIFI_FOUND          223
#define IDS_WIFI_JOINING        225
#define IDS_WIFI_JOINED         226
#define IDS_WIFI_WRONG          227
#define IDS_WIFI_FAILED         228
#define IDS_WIFI_FORGOTTEN      229
#define IDS_WIFI_SHORT          230
#define IDS_TAB_GENERAL         231
#define IDS_TAB_GROUPS          232
#define IDS_TAB_FILES           233
#define IDS_TAB_SHELL           234
#define IDS_TAB_STARTUP         235
#define IDS_NETWORK_LIST        236
#define IDS_NETWORK_CONNECTIONS 237
#define IDS_NETWORK_MENU        238
#define IDS_NETMENU_LIST        239
#define IDS_NETMENU_SETTINGS    240
#define IDS_NETMENU_CONNECTIONS 241
#define IDS_DESKWORD            242
#define IDS_DESKNUMBER          243
#define IDS_DESKOF              244
#define IDS_DESKHERE            246
#define IDS_DESKWINDOW          247
#define IDS_DESKWINDOWS         248
#define IDS_DESKNEW             249
#define IDS_DESKCLOSE           250
#define IDS_DESKKEYS_NONE       251     /* and the three after it, in the order of DESKKEYS_* */
#define IDS_DESKKEYS_WINCTRL    252
#define IDS_DESKKEYS_WINCTRLALT 253
#define IDS_DESKKEYS_WINCTRLSHIFT 254
#define IDS_DESKFULL            255
#define IDS_DESKSLIMIT          256
#define IDS_ACTION_DESKTOP      257
#define IDS_DESKLIST            258
#define IDS_DESKTASKS           259
#define IDS_ACTION_TASKS        260
#define IDS_TOAST_PICTURE       261
#define IDS_MINIMIZEDMORE       262
#define IDS_NUMBERKEY           263
#define IDS_NUMBERFREE          264
#define IDS_NUMBERLABEL         265
#define IDS_NUMBERHAS           266
#define IDS_ONLYYOURS           267
#define IDS_YOURSOFTWO          268
#define IDS_FOREVERYONE         269
#define IDS_ALTTAB_WINDOWS      270     /* and the two after it, in the order of ALTTAB_* */
#define IDS_ALTTAB_OURS         271
#define IDS_ALTTAB_WITHOUT      272
#define IDS_KEYS_SHELL          273     /* the second half of IDS_KEYS: a text here has at most 4096 characters */
#define IDS_VOLUME_MIXER        274     /* and the three after it, in the order of VOLUMEOPENS_* */
#define IDS_VOLUME_SOUND        275
#define IDS_VOLUME_SETTINGS     276
#define IDS_VOLUME_MENU         277
#define IDS_VOLMENU_MIXER       278     /* and the two after it, in the same order */
#define IDS_VOLMENU_SOUND       279
#define IDS_VOLMENU_SETTINGS    280
#define IDS_WS_HOME             281
#define IDS_WS_NOW              282
#define IDS_WS_NONE             283
#define IDS_WS_NEWTITLE         284
#define IDS_WS_RENAMETITLE      285
#define IDS_WS_NAMELABEL        286
#define IDS_WS_EXISTS           287
#define IDS_WS_FULL             288
#define IDS_WS_ALLHERE          289
#define IDS_WS_DELETE           290
#define IDS_WS_INALL            291
#define IDS_WS_GROUPSTITLE      292
#define IDS_WS_VIEW             293
#define IDS_WS_ONLYVIEW         294
#define IDS_TWIN                295
#define IDS_TWINS               296
#define IDS_KEYOFITEM           297
#define IDS_KEYTAKEN            298
#define IDS_PASTED              299
#define IDS_PASTEFAIL           300
#define IDS_NOTHINGCOPIED       301
#define IDS_RESULTSORDER        302
#define IDS_NOTHINGTOARRANGE    303
#define IDS_START_LAST          304     /* these follow each other, as STARTGROUPS_* in settings.h */
#define IDS_START_SAVED         305
#define IDS_START_MAIN          306
#define IDS_TAKEOUT             307
#define IDS_WS_TAKENOUT         308
#define IDS_WS_OFF              309
#define IDS_WS_MENU             310
#define IDS_WS_ALSO             311
#define IDS_PIC_TITLE           312
#define IDS_PIC_OWN             313
#define IDS_PIC_FILE            314
#define IDS_PIC_GROUP           315
#define IDS_PIC_WINDOW          316
#define IDS_PIC_TOOLBOX         317
#define IDS_PIC_STARTUP         318
#define IDS_PIC_DICE            319
#define IDS_PIC_CASSETTE        320
#define IDS_PIC_BRIEFCASE       321
#define IDS_PIC_EAR             322
#define IDS_PIC_GLASS           323
#define IDS_PIC_NETWORK         324
#define IDS_PIC_MIC             325
#define IDS_PIC_GLOBE           326
#define IDS_PIC_LETTER          327
#define IDS_PIC_PALETTE         328
#define IDS_PIC_STAR            329
#define IDS_PIC_DESKTOP         330
#define IDS_KEY_MINIMIZED       331
#define IDS_MINIMIZEDWORD       332
#define IDS_MINIMIZEDNONE       333
#define IDS_MINIMIZEDITEM       334
#define IDS_TURNPREVIOUS        335
#define IDS_TURNNEXT            336
#define IDS_TURNPREVIOUSMORE    337
#define IDS_TURNNEXTMORE        338
#define IDS_ICONLINE            339
#define IDS_ICONSWORD           340
#define IDS_EXIT_UPDATEOFF      341
#define IDS_EXIT_UPDATERESTART  342
#define IDS_EXITTITLE           343
#define IDS_EXITLOOK_LIST       344     /* and the one after it, in the order of EXITLOOK_* */
#define IDS_EXITLOOK_BUTTONS    345
#define IDS_IMPORT_NONAME       346
#define IDS_IMPORT_IMPORTED     347
#define IDS_IMPORT_EMPTY        348
#define IDS_IMPORT_ONE          349
#define IDS_IMPORT_ONEREADY     350
#define IDS_IMPORT_ITEMS        351
#define IDS_IMPORT_BAD          352
#define IDS_IMPORT_AS           353
#define IDS_IMPORT_READY        354
#define IDS_IMPORT_MISSING      355
#define IDS_IMPORT_BARE         356
#define IDS_IMPORT_REMOTE       357
#define IDS_IMPORT_NOITEMS      358
#define IDS_IMPORT_CHANGED      359
#define IDS_IMPORT_CHANGEDONE   360
#define IDS_IMPORT_FAILED       361
#define IDS_IMPORT_NONE         362
#define IDS_IMPORT_NOGROUP      363
#define IDS_IMPORT_FILTER       364
#define IDS_IMPORT_TITLE        365
#define IDS_IMPORT_LETTERS      366
/* 366 to 371 are the letters, in the order of importdlg.c */
#define IDS_IMPORT_KEY          372
#define IDS_IMPORT_KEYTAKEN     373
#define IDS_IMPORT_FOUND        374
#define IDS_IMPORT_SHARED       375
#define IDS_IMPORT_UNREAD       376
#define IDS_IMPORT_NOREG        377
#define IDS_PLAN_GROUPS         378     /* and the one after it: for one, and for many */
#define IDS_PLAN_ALLITEMS       380     /* and the one after it: for one, and for many */
#define IDS_PLAN_ITEMS          382     /* and the one after it: for one, and for many */
#define IDS_PLAN_ADDED          384
#define IDS_PLAN_NEW            385
#define IDS_PLAN_SAME           386     /* and the one after it: for one, and for many */
#define IDS_PLAN_NUMBER         388     /* and the one after it: for one, and for many */
#define IDS_PLAN_BARE           390     /* and the one after it: for one, and for many */
#define IDS_PLAN_NOTYET         392
#define IDS_DONE_NEW            393     /* and the one after it: for one, and for many */
#define IDS_DONE_ADDED          395     /* and the one after it: for one, and for many */
#define IDS_DONE_ITEMS          397     /* and the one after it: for one, and for many */
#define IDS_DONE_SAME           399     /* and the one after it: for one, and for many */
#define IDS_DONE_FAILED         401     /* and the one after it: for one, and for many */
#define IDS_DONE_WHICH          403
#define IDS_DONE_NOTHING        404
#define IDS_IMPORT_TWINSAME     405
#define IDS_IMPORT_TWINNAME     406
#define IDS_IMPORT_WIZARD       407
#define IDS_IMPORT_DELETEOLD    408
#define IDS_IMPORT_DELETEFAIL   409
#define IDS_IMPORT_ISHERE       410
#define IDS_DESKMENU            411
#define IDS_DESKMENU_FAILED     412
/* 440 to 559 belong to others. */
#define IDS_EXPORT_GROUPS       560     /* and the one after it: for one, and for many */
#define IDS_EXPORT_GROUPSDONE   562     /* and the one after it: for one, and for many */
#define IDS_EXPORT_ITEMSDONE    564     /* and the one after it: for one, and for many */
#define IDS_EXPORT_NOPROGRAM    566     /* and the one after it: for one, and for many */
#define IDS_EXPORT_LETTERS      568     /* and the one after it: for one, and for many */
#define IDS_EXPORT_LONG         570     /* and the one after it: for one, and for many */
#define IDS_EXPORT_LONGNAMES    572     /* and the one after it: for one, and for many */
#define IDS_EXPORT_HOW          574     /* and the two after it, in the order of EXPORT_* */
#define IDS_EXPORT_INTO         577
#define IDS_EXPORT_PARTS        578
#define IDS_EXPORT_CATALOG      579
#define IDS_EXPORT_NOTYET       580
#define IDS_EXPORT_FAILED       581
#define IDS_EXPORT_WHERE        582
#define IDS_EXPORT_FOLDERNAME   583
#define IDS_EXPORT_BROWSE       584
#define IDS_EXPORT_NOFOLDER     585
#define IDS_EXPORT_WIZARD       586
#define IDS_IMPORT_BROWSE       587
#define IDS_EXPORT_LEFT         588
#define IDS_EXPORT_MORELEFT     589     /* and the one after it: for one, and for many */
#define IDS_EXPORT_PLAIN        591     /* and the one after it: for one, and for many */
#define IDS_IMPORT_MORE         593
#define IDS_EXPORT_TITLES       594     /* and the one after it: for one, and for many */
#define IDS_PIC_PHOTO           596
#define IDS_PIC_NOPHOTO         597
#define IDS_PIC_NOTKEPT         598
#define IDS_WS_PLACE            599
#define IDS_ABOUT_PHYSICAL      612
#define IDS_EXIT_TURNOFF        613
#define IDS_EXIT_UPDATETURNOFF  614
#define IDS_EXIT_STANDBY        615
#define IDS_PIC_TELEPHONE       600
#define IDS_PIC_FLOPPY          601
#define IDS_PIC_GEAR            602
#define IDS_PIC_BOOKMARK        603
#define IDS_PIC_YOYO            604
#define IDS_PIC_LAMP            605
#define IDS_PIC_CDCASE          606
#define IDS_PIC_NEWSPAPER       607
#define IDS_PIC_KEY             608
#define IDS_PIC_CUP             609
#define IDS_PIC_CAMERA          610
#define IDS_PIC_NOTE            611

/* What helps to see and to know: the kinds of notifications, and About PMShell */
#define DLG_ABOUT               225
#define IDC_ABOUTPICTURE        1190
#define IDC_ABOUTTEXT           1192
#define IDC_UPDATEBAR           1191
#define IDS_NOTEKIND            480
#define IDS_NOTEKIND_INFO       481     /* these follow each other, as NIIF_* */
#define IDS_NOTEKIND_WARNING    482
#define IDS_NOTEKIND_ERROR      483
#define IDS_ABOUT_VERSION       484
#define IDS_ABOUT_WINDOWS       485
#define IDS_ABOUT_MEMORY        486
#define IDS_ABOUT_WEB           487
#define IDS_ABOUT_LICENSE       488
#define IDS_ABOUT_32BIT         489
#define IDS_ABOUT_64BIT         490
#define IDS_ABOUT_ARM           491
#define IDS_WINDOWS_ANY         492
#define IDS_WINDOWS_SERVER      493
#define IDS_WINDOWS_2000        494
#define IDS_WINDOWS_XP          495
#define IDS_WINDOWS_VISTA       496
#define IDS_WINDOWS_7           497
#define IDS_WINDOWS_8           498
#define IDS_WINDOWS_81          499
#define IDS_WINDOWS_10          500
#define IDS_WINDOWS_11          501

/* How the groups look */
#define IDS_ICONSIZE_SMALL      440     /* and the three after it, in the order of ICONSIZE_* in settings.h */
#define IDS_BACKDROP_PLAIN      444     /* and the nine after it, in the order of BACKDROP_* in settings.h */
#define IDS_BACK_NOPICTURE      454
#define IDS_BACK_FILTER         455
#define IDS_BACK_PICKTITLE      456
#define IDS_COLOR_DEFAULT       457
#define IDS_COLOR_FIRST         458     /* and the fourteen after it, in the order of colordlg.c */
#define IDS_COLOR_MIXED         473
#define IDS_COLOR_GROUPTITLE    474
#define IDS_COLOR_BACKTITLE     475
#define IDS_COLOR_BUTTON        476
#define IDS_EMPTYHINT           477

/* Find, with the settings of Windows: 520 to 559 */
#define IDS_FIND_SETTING        520
#define IDS_FIND_PROGRAMS       521
#define IDS_FIND_SETTINGS       522
#define IDS_FIND_SETTINGSBEST   523
#define IDS_FIND_BACK           524
#define IDS_FIND_ANDSETTINGS    525
#define IDS_FIND_ANDSETTING     526
#define IDS_FIND_NAMEBOTH       527
#define IDS_FIND_NONEBOTH       528
#define IDS_FIND_ONLYOPEN       529
#define IDS_FINDIN_ALL          530     /* and the one after it, in the order of FINDIN_* */
#define IDS_FINDIN_PROGRAMS     531
