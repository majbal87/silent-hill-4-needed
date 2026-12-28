/* The names of the files that describe saved games, and the tags in them. Every source file that includes this carries all of it, used or not: the program holds the block several times
   (0x20e9ec, 0x20eb4c, 0x20ed4c ...), which shows where one file ends and the next begins. The names are the reference's; those marked ours are new in this version of the library. */
#define ARRAYSIZE(a) (sizeof(a) / sizeof(a[0]))

static const char g_cszSaveMetaFileName[] = "\\SaveMeta.xbx";
static const int   g_cchSaveMetaFileName   = ARRAYSIZE(g_cszSaveMetaFileName) - 1;
static const char g_cszTitleMetaFileName[] = "\\TitleMeta.xbx";
static const int   g_cchTitleMetaFileName   = ARRAYSIZE(g_cszTitleMetaFileName) - 1;
static const char g_cszTitleImageFileName[] = "\\TitleImage.xbx";
static const int   g_cchTitleImageFileName   = ARRAYSIZE(g_cszTitleImageFileName) - 1;
static const char g_cszSaveImageFileName[] = "\\SaveImage.xbx";
static const int   g_cchSaveImageFileName   = ARRAYSIZE(g_cszSaveImageFileName) - 1;
static const char g_cszContentMetaFileName[] = "\\ContentMeta.xbx";                    /* ours */
static const int   g_cchContentMetaFileName   = ARRAYSIZE(g_cszContentMetaFileName) - 1;
static const WCHAR g_cszNameTag[] = L"Name";
static const WCHAR g_cszTitleNameTag[] = L"TitleName";
static const char g_cszStar[] = "*";
static const int   g_cchStar   = ARRAYSIZE(g_cszStar) - 1;
static const char g_cszContentStar[] = "$C\\*";                                        /* ours */
static const int   g_cchContentStar   = ARRAYSIZE(g_cszContentStar) - 1;
static const char g_cszContentDirectory[] = "$C\\";                                    /* ours */
static const int   g_cchContentDirectory   = ARRAYSIZE(g_cszContentDirectory) - 1;
static const WCHAR g_cszDefaultTag[] = L"[Default]";                                   /* ours */
static const WCHAR g_cszCRLF[] = L"\r\n";
static const WCHAR g_cszNoCopyTrue[] = L"NoCopy=1\r\n";
static const WCHAR g_chEqual = L'=';
static const WCHAR g_chUnicodeSignature = 0xfeff;
