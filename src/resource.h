#ifndef FT_RESOURCE_H
#define FT_RESOURCE_H

#define IDD_HASH      100
#define IDD_LIST      101

/* Solo en el instalador: los archivos que instala. */
#define IDR_FORCETOOL 300
#define IDR_FTOOL     301
#define IDR_LICENSE   302

/* Textos del menú contextual: los lee Windows ("@ForceTool.exe,-200"). */
#define IDS_KILL      200
#define IDS_SHRED     201
#define IDS_HASH      202
#define IDS_VERIFY    203
#define IDS_LOCKS     204
#define IDS_INFO      205
#define IDS_REBOOT    206
#define IDS_DUPES     207
#define IDS_CHECK     208
#define IDS_SHREDDIR  209
#define IDS_SUMSTYPE  210

#define IDC_FILE      1001
#define IDC_PROGRESS  1002
#define IDC_EXPECTED  1003
#define IDC_VERDICT   1004
#define IDC_PASTE     1005
#define IDC_SAVE      1006
#define IDC_STATUS    1007
#define IDC_CAPTION   1008
#define IDC_VIRUSTOTAL 1009
#define IDC_LIST      1010
#define IDC_COPY      1011

/* Una fila por algoritmo: base + HashAlgo. */
#define IDC_HEX_BASE  1100
#define IDC_COPY_BASE 1200

#endif /* FT_RESOURCE_H */
