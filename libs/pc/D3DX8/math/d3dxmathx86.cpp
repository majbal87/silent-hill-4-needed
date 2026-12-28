/* d3dxmathx86.cpp: the functions of D3DX's mathematics that are written by hand for the old floating point unit (x87), for processors with neither 3DNow! nor SSE. Written anew from the library's code. That it is hand-written
 * there too is our conclusion from the instructions. The clearest sign is ffree, 13 times here: in the objects of the game's own source this compiler never writes it. fxch it does write, but here fxch goes by turns
 * from one to the other of three or four sums that lie on the unit's stack at the same time; our guess: so that no addition has to wait for the multiplication just before it.
 * The names of the functions, invSqrtTab, a1 and a2 are the library's. */
#include "d3dxmath.h"

/* 1 / root(x) as 512 straight pieces: 256 for x from 0.5 to 1 and 256 from 1 to 2. Each has a slope and what the line has at x = 0. The rule was found from the numbers and gives all 1,024 exactly: take 1 / root of both
 * ends as floats and draw the line through them. So the roots stand here (each twice: at the end of one piece and at the beginning of the next), and the compiler works out the lines */
#define LINE(x, pieces, y0, y1)     ((y1) - (y0)) * pieces, (y0) - ((y1) - (y0)) * pieces * (x),
#define LOW(i, y0, y1)              LINE(0.5f + i / 512.0f, 512.0f, y0, y1)
#define HIGH(i, y0, y1)             LINE(1.0f + i / 256.0f, 256.0f, y0, y1)

static float invSqrtTab[1024] = {
    LOW(0, 1.4142135f, 1.4114594f) LOW(1, 1.4114594f, 1.4087214f) LOW(2, 1.4087214f, 1.4059993f) LOW(3, 1.4059993f, 1.4032928f)
    LOW(4, 1.4032928f, 1.400602f) LOW(5, 1.400602f, 1.3979264f) LOW(6, 1.3979264f, 1.3952663f) LOW(7, 1.3952663f, 1.3926213f)
    LOW(8, 1.3926213f, 1.3899912f) LOW(9, 1.3899912f, 1.387376f) LOW(10, 1.387376f, 1.3847754f) LOW(11, 1.3847754f, 1.3821895f)
    LOW(12, 1.3821895f, 1.3796179f) LOW(13, 1.3796179f, 1.3770608f) LOW(14, 1.3770608f, 1.3745177f) LOW(15, 1.3745177f, 1.3719887f)
    LOW(16, 1.3719887f, 1.3694736f) LOW(17, 1.3694736f, 1.3669722f) LOW(18, 1.3669722f, 1.3644845f) LOW(19, 1.3644845f, 1.3620105f)
    LOW(20, 1.3620105f, 1.3595498f) LOW(21, 1.3595498f, 1.3571023f) LOW(22, 1.3571023f, 1.354668f) LOW(23, 1.354668f, 1.3522468f)
    LOW(24, 1.3522468f, 1.3498385f) LOW(25, 1.3498385f, 1.3474431f) LOW(26, 1.3474431f, 1.3450603f) LOW(27, 1.3450603f, 1.3426902f)
    LOW(28, 1.3426902f, 1.3403325f) LOW(29, 1.3403325f, 1.3379872f) LOW(30, 1.3379872f, 1.3356541f) LOW(31, 1.3356541f, 1.3333334f)
    LOW(32, 1.3333334f, 1.3310245f) LOW(33, 1.3310245f, 1.3287277f) LOW(34, 1.3287277f, 1.3264427f) LOW(35, 1.3264427f, 1.3241694f)
    LOW(36, 1.3241694f, 1.3219078f) LOW(37, 1.3219078f, 1.3196578f) LOW(38, 1.3196578f, 1.3174192f) LOW(39, 1.3174192f, 1.3151919f)
    LOW(40, 1.3151919f, 1.3129759f) LOW(41, 1.3129759f, 1.3107711f) LOW(42, 1.3107711f, 1.3085773f) LOW(43, 1.3085773f, 1.3063946f)
    LOW(44, 1.3063946f, 1.3042226f) LOW(45, 1.3042226f, 1.3020616f) LOW(46, 1.3020616f, 1.2999111f) LOW(47, 1.2999111f, 1.2977713f)
    LOW(48, 1.2977713f, 1.2956421f) LOW(49, 1.2956421f, 1.2935233f) LOW(50, 1.2935233f, 1.2914149f) LOW(51, 1.2914149f, 1.2893168f)
    LOW(52, 1.2893168f, 1.2872288f) LOW(53, 1.2872288f, 1.2851509f) LOW(54, 1.2851509f, 1.2830831f) LOW(55, 1.2830831f, 1.2810252f)
    LOW(56, 1.2810252f, 1.2789773f) LOW(57, 1.2789773f, 1.276939f) LOW(58, 1.276939f, 1.2749106f) LOW(59, 1.2749106f, 1.2728916f)
    LOW(60, 1.2728916f, 1.2708824f) LOW(61, 1.2708824f, 1.2688825f) LOW(62, 1.2688825f, 1.2668921f) LOW(63, 1.2668921f, 1.264911f)
    LOW(64, 1.264911f, 1.2629392f) LOW(65, 1.2629392f, 1.2609767f) LOW(66, 1.2609767f, 1.2590232f) LOW(67, 1.2590232f, 1.2570788f)
    LOW(68, 1.2570788f, 1.2551433f) LOW(69, 1.2551433f, 1.2532167f) LOW(70, 1.2532167f, 1.251299f) LOW(71, 1.251299f, 1.2493901f)
    LOW(72, 1.2493901f, 1.2474899f) LOW(73, 1.2474899f, 1.2455983f) LOW(74, 1.2455983f, 1.2437153f) LOW(75, 1.2437153f, 1.2418408f)
    LOW(76, 1.2418408f, 1.2399749f) LOW(77, 1.2399749f, 1.2381172f) LOW(78, 1.2381172f, 1.2362678f) LOW(79, 1.2362678f, 1.2344269f)
    LOW(80, 1.2344269f, 1.2325939f) LOW(81, 1.2325939f, 1.2307693f) LOW(82, 1.2307693f, 1.2289526f) LOW(83, 1.2289526f, 1.227144f)
    LOW(84, 1.227144f, 1.2253433f) LOW(85, 1.2253433f, 1.2235506f) LOW(86, 1.2235506f, 1.2217656f) LOW(87, 1.2217656f, 1.2199886f)
    LOW(88, 1.2199886f, 1.2182192f) LOW(89, 1.2182192f, 1.2164575f) LOW(90, 1.2164575f, 1.2147034f) LOW(91, 1.2147034f, 1.2129569f)
    LOW(92, 1.2129569f, 1.2112179f) LOW(93, 1.2112179f, 1.2094864f) LOW(94, 1.2094864f, 1.2077621f) LOW(95, 1.2077621f, 1.2060454f)
    LOW(96, 1.2060454f, 1.2043359f) LOW(97, 1.2043359f, 1.2026336f) LOW(98, 1.2026336f, 1.2009386f) LOW(99, 1.2009386f, 1.1992507f)
    LOW(100, 1.1992507f, 1.1975698f) LOW(101, 1.1975698f, 1.1958961f) LOW(102, 1.1958961f, 1.1942294f) LOW(103, 1.1942294f, 1.1925696f)
    LOW(104, 1.1925696f, 1.1909167f) LOW(105, 1.1909167f, 1.1892706f) LOW(106, 1.1892706f, 1.1876314f) LOW(107, 1.1876314f, 1.1859989f)
    LOW(108, 1.1859989f, 1.1843731f) LOW(109, 1.1843731f, 1.182754f) LOW(110, 1.182754f, 1.1811415f) LOW(111, 1.1811415f, 1.1795356f)
    LOW(112, 1.1795356f, 1.1779363f) LOW(113, 1.1779363f, 1.1763434f) LOW(114, 1.1763434f, 1.174757f) LOW(115, 1.174757f, 1.1731769f)
    LOW(116, 1.1731769f, 1.1716032f) LOW(117, 1.1716032f, 1.1700358f) LOW(118, 1.1700358f, 1.1684748f) LOW(119, 1.1684748f, 1.16692f)
    LOW(120, 1.16692f, 1.1653713f) LOW(121, 1.1653713f, 1.1638287f) LOW(122, 1.1638287f, 1.1622924f) LOW(123, 1.1622924f, 1.160762f)
    LOW(124, 1.160762f, 1.1592377f) LOW(125, 1.1592377f, 1.1577194f) LOW(126, 1.1577194f, 1.156207f) LOW(127, 1.156207f, 1.1547005f)
    LOW(128, 1.1547005f, 1.1531999f) LOW(129, 1.1531999f, 1.1517051f) LOW(130, 1.1517051f, 1.1502162f) LOW(131, 1.1502162f, 1.148733f)
    LOW(132, 1.148733f, 1.1472555f) LOW(133, 1.1472555f, 1.1457838f) LOW(134, 1.1457838f, 1.1443176f) LOW(135, 1.1443176f, 1.1428572f)
    LOW(136, 1.1428572f, 1.1414022f) LOW(137, 1.1414022f, 1.1399528f) LOW(138, 1.1399528f, 1.1385089f) LOW(139, 1.1385089f, 1.1370705f)
    LOW(140, 1.1370705f, 1.1356375f) LOW(141, 1.1356375f, 1.1342099f) LOW(142, 1.1342099f, 1.1327877f) LOW(143, 1.1327877f, 1.1313709f)
    LOW(144, 1.1313709f, 1.1299592f) LOW(145, 1.1299592f, 1.128553f) LOW(146, 1.128553f, 1.127152f) LOW(147, 1.127152f, 1.125756f)
    LOW(148, 1.125756f, 1.1243654f) LOW(149, 1.1243654f, 1.1229799f) LOW(150, 1.1229799f, 1.1215994f) LOW(151, 1.1215994f, 1.1202241f)
    LOW(152, 1.1202241f, 1.1188538f) LOW(153, 1.1188538f, 1.1174885f) LOW(154, 1.1174885f, 1.1161282f) LOW(155, 1.1161282f, 1.1147728f)
    LOW(156, 1.1147728f, 1.1134224f) LOW(157, 1.1134224f, 1.1120769f) LOW(158, 1.1120769f, 1.1107363f) LOW(159, 1.1107363f, 1.1094004f)
    LOW(160, 1.1094004f, 1.1080694f) LOW(161, 1.1080694f, 1.1067431f) LOW(162, 1.1067431f, 1.1054217f) LOW(163, 1.1054217f, 1.1041049f)
    LOW(164, 1.1041049f, 1.1027929f) LOW(165, 1.1027929f, 1.1014854f) LOW(166, 1.1014854f, 1.1001827f) LOW(167, 1.1001827f, 1.0988845f)
    LOW(168, 1.0988845f, 1.0975909f) LOW(169, 1.0975909f, 1.0963019f) LOW(170, 1.0963019f, 1.0950174f) LOW(171, 1.0950174f, 1.0937375f)
    LOW(172, 1.0937375f, 1.092462f) LOW(173, 1.092462f, 1.0911909f) LOW(174, 1.0911909f, 1.0899243f) LOW(175, 1.0899243f, 1.0886621f)
    LOW(176, 1.0886621f, 1.0874043f) LOW(177, 1.0874043f, 1.0861508f) LOW(178, 1.0861508f, 1.0849016f) LOW(179, 1.0849016f, 1.0836568f)
    LOW(180, 1.0836568f, 1.0824162f) LOW(181, 1.0824162f, 1.0811799f) LOW(182, 1.0811799f, 1.0799477f) LOW(183, 1.0799477f, 1.0787197f)
    LOW(184, 1.0787197f, 1.077496f) LOW(185, 1.077496f, 1.0762764f) LOW(186, 1.0762764f, 1.0750611f) LOW(187, 1.0750611f, 1.0738497f)
    LOW(188, 1.0738497f, 1.0726424f) LOW(189, 1.0726424f, 1.0714393f) LOW(190, 1.0714393f, 1.0702401f) LOW(191, 1.0702401f, 1.069045f)
    LOW(192, 1.069045f, 1.0678538f) LOW(193, 1.0678538f, 1.0666667f) LOW(194, 1.0666667f, 1.0654835f) LOW(195, 1.0654835f, 1.0643041f)
    LOW(196, 1.0643041f, 1.0631288f) LOW(197, 1.0631288f, 1.0619572f) LOW(198, 1.0619572f, 1.0607897f) LOW(199, 1.0607897f, 1.0596259f)
    LOW(200, 1.0596259f, 1.058466f) LOW(201, 1.058466f, 1.0573097f) LOW(202, 1.0573097f, 1.0561574f) LOW(203, 1.0561574f, 1.0550088f)
    LOW(204, 1.0550088f, 1.0538639f) LOW(205, 1.0538639f, 1.0527227f) LOW(206, 1.0527227f, 1.0515852f) LOW(207, 1.0515852f, 1.0504515f)
    LOW(208, 1.0504515f, 1.0493213f) LOW(209, 1.0493213f, 1.0481949f) LOW(210, 1.0481949f, 1.0470719f) LOW(211, 1.0470719f, 1.0459527f)
    LOW(212, 1.0459527f, 1.044837f) LOW(213, 1.044837f, 1.0437249f) LOW(214, 1.0437249f, 1.0426164f) LOW(215, 1.0426164f, 1.0415113f)
    LOW(216, 1.0415113f, 1.0404097f) LOW(217, 1.0404097f, 1.0393116f) LOW(218, 1.0393116f, 1.0382171f) LOW(219, 1.0382171f, 1.037126f)
    LOW(220, 1.037126f, 1.0360383f) LOW(221, 1.0360383f, 1.034954f) LOW(222, 1.034954f, 1.0338731f) LOW(223, 1.0338731f, 1.0327955f)
    LOW(224, 1.0327955f, 1.0317214f) LOW(225, 1.0317214f, 1.0306506f) LOW(226, 1.0306506f, 1.0295831f) LOW(227, 1.0295831f, 1.0285189f)
    LOW(228, 1.0285189f, 1.0274581f) LOW(229, 1.0274581f, 1.0264004f) LOW(230, 1.0264004f, 1.0253462f) LOW(231, 1.0253462f, 1.0242951f)
    LOW(232, 1.0242951f, 1.0232471f) LOW(233, 1.0232471f, 1.0222025f) LOW(234, 1.0222025f, 1.0211611f) LOW(235, 1.0211611f, 1.0201228f)
    LOW(236, 1.0201228f, 1.0190876f) LOW(237, 1.0190876f, 1.0180557f) LOW(238, 1.0180557f, 1.0170268f) LOW(239, 1.0170268f, 1.016001f)
    LOW(240, 1.016001f, 1.0149784f) LOW(241, 1.0149784f, 1.0139588f) LOW(242, 1.0139588f, 1.0129423f) LOW(243, 1.0129423f, 1.0119288f)
    LOW(244, 1.0119288f, 1.0109184f) LOW(245, 1.0109184f, 1.0099111f) LOW(246, 1.0099111f, 1.0089066f) LOW(247, 1.0089066f, 1.0079052f)
    LOW(248, 1.0079052f, 1.0069069f) LOW(249, 1.0069069f, 1.0059114f) LOW(250, 1.0059114f, 1.0049188f) LOW(251, 1.0049188f, 1.0039293f)
    LOW(252, 1.0039293f, 1.0029427f) LOW(253, 1.0029427f, 1.0019588f) LOW(254, 1.0019588f, 1.000978f) LOW(255, 1.000978f, 1.0f)
    HIGH(0, 1.0f, 0.9980526f) HIGH(1, 0.9980526f, 0.9961165f) HIGH(2, 0.9961165f, 0.99419165f) HIGH(3, 0.99419165f, 0.99227786f)
    HIGH(4, 0.99227786f, 0.99037516f) HIGH(5, 0.99037516f, 0.9884833f) HIGH(6, 0.9884833f, 0.98660225f) HIGH(7, 0.98660225f, 0.9847319f)
    HIGH(8, 0.9847319f, 0.9828722f) HIGH(9, 0.9828722f, 0.98102295f) HIGH(10, 0.98102295f, 0.9791841f) HIGH(11, 0.9791841f, 0.97735554f)
    HIGH(12, 0.97735554f, 0.97553724f) HIGH(13, 0.97553724f, 0.973729f) HIGH(14, 0.973729f, 0.9719308f) HIGH(15, 0.9719308f, 0.9701425f)
    HIGH(16, 0.9701425f, 0.96836406f) HIGH(17, 0.96836406f, 0.96659535f) HIGH(18, 0.96659535f, 0.9648363f) HIGH(19, 0.9648363f, 0.96308684f)
    HIGH(20, 0.96308684f, 0.9613468f) HIGH(21, 0.9613468f, 0.95961624f) HIGH(22, 0.95961624f, 0.9578949f) HIGH(23, 0.9578949f, 0.9561829f)
    HIGH(24, 0.9561829f, 0.95448f) HIGH(25, 0.95448f, 0.95278615f) HIGH(26, 0.95278615f, 0.9511013f) HIGH(27, 0.9511013f, 0.94942534f)
    HIGH(28, 0.94942534f, 0.9477582f) HIGH(29, 0.9477582f, 0.9460998f) HIGH(30, 0.9460998f, 0.94445014f) HIGH(31, 0.94445014f, 0.94280905f)
    HIGH(32, 0.94280905f, 0.9411765f) HIGH(33, 0.9411765f, 0.93955237f) HIGH(34, 0.93955237f, 0.9379366f) HIGH(35, 0.9379366f, 0.9363292f)
    HIGH(36, 0.9363292f, 0.93473f) HIGH(37, 0.93473f, 0.93313897f) HIGH(38, 0.93313897f, 0.931556f) HIGH(39, 0.931556f, 0.9299811f)
    HIGH(40, 0.9299811f, 0.92841417f) HIGH(41, 0.92841417f, 0.9268551f) HIGH(42, 0.9268551f, 0.9253039f) HIGH(43, 0.9253039f, 0.9237604f)
    HIGH(44, 0.9237604f, 0.92222464f) HIGH(45, 0.92222464f, 0.92069656f) HIGH(46, 0.92069656f, 0.919176f) HIGH(47, 0.919176f, 0.9176629f)
    HIGH(48, 0.9176629f, 0.9161573f) HIGH(49, 0.9161573f, 0.91465914f) HIGH(50, 0.91465914f, 0.91316825f) HIGH(51, 0.91316825f, 0.91168463f)
    HIGH(52, 0.91168463f, 0.9102082f) HIGH(53, 0.9102082f, 0.9087389f) HIGH(54, 0.9087389f, 0.90727675f) HIGH(55, 0.90727675f, 0.9058216f)
    HIGH(56, 0.9058216f, 0.90437347f) HIGH(57, 0.90437347f, 0.9029322f) HIGH(58, 0.9029322f, 0.9014979f) HIGH(59, 0.9014979f, 0.9000703f)
    HIGH(60, 0.9000703f, 0.8986495f) HIGH(61, 0.8986495f, 0.89723545f) HIGH(62, 0.89723545f, 0.895828f) HIGH(63, 0.895828f, 0.8944272f)
    HIGH(64, 0.8944272f, 0.8930329f) HIGH(65, 0.8930329f, 0.89164513f) HIGH(66, 0.89164513f, 0.8902638f) HIGH(67, 0.8902638f, 0.8888889f)
    HIGH(68, 0.8888889f, 0.8875203f) HIGH(69, 0.8875203f, 0.88615805f) HIGH(70, 0.88615805f, 0.88480204f) HIGH(71, 0.88480204f, 0.88345224f)
    HIGH(72, 0.88345224f, 0.88210857f) HIGH(73, 0.88210857f, 0.88077104f) HIGH(74, 0.88077104f, 0.87943953f) HIGH(75, 0.87943953f, 0.8781141f)
    HIGH(76, 0.8781141f, 0.8767946f) HIGH(77, 0.8767946f, 0.87548107f) HIGH(78, 0.87548107f, 0.8741734f) HIGH(79, 0.8741734f, 0.8728716f)
    HIGH(80, 0.8728716f, 0.87157553f) HIGH(81, 0.87157553f, 0.8702853f) HIGH(82, 0.8702853f, 0.86900073f) HIGH(83, 0.86900073f, 0.86772186f)
    HIGH(84, 0.86772186f, 0.8664486f) HIGH(85, 0.8664486f, 0.8651809f) HIGH(86, 0.8651809f, 0.8639188f) HIGH(87, 0.8639188f, 0.8626622f)
    HIGH(88, 0.8626622f, 0.86141104f) HIGH(89, 0.86141104f, 0.86016536f) HIGH(90, 0.86016536f, 0.858925f) HIGH(91, 0.858925f, 0.85769004f)
    HIGH(92, 0.85769004f, 0.8564604f) HIGH(93, 0.8564604f, 0.855236f) HIGH(94, 0.855236f, 0.85401684f) HIGH(95, 0.85401684f, 0.8528029f)
    HIGH(96, 0.8528029f, 0.8515941f) HIGH(97, 0.8515941f, 0.85039043f) HIGH(98, 0.85039043f, 0.84919184f) HIGH(99, 0.84919184f, 0.8479983f)
    HIGH(100, 0.8479983f, 0.8468098f) HIGH(101, 0.8468098f, 0.8456263f) HIGH(102, 0.8456263f, 0.84444773f) HIGH(103, 0.84444773f, 0.84327406f)
    HIGH(104, 0.84327406f, 0.84210527f) HIGH(105, 0.84210527f, 0.8409413f) HIGH(106, 0.8409413f, 0.83978224f) HIGH(107, 0.83978224f, 0.8386279f)
    HIGH(108, 0.8386279f, 0.8374783f) HIGH(109, 0.8374783f, 0.8363334f) HIGH(110, 0.8363334f, 0.8351932f) HIGH(111, 0.8351932f, 0.8340576f)
    HIGH(112, 0.8340576f, 0.83292675f) HIGH(113, 0.83292675f, 0.8318004f) HIGH(114, 0.8318004f, 0.8306786f) HIGH(115, 0.8306786f, 0.82956135f)
    HIGH(116, 0.82956135f, 0.8284486f) HIGH(117, 0.8284486f, 0.8273403f) HIGH(118, 0.8273403f, 0.8262364f) HIGH(119, 0.8262364f, 0.825137f)
    HIGH(120, 0.825137f, 0.8240419f) HIGH(121, 0.8240419f, 0.8229512f) HIGH(122, 0.8229512f, 0.8218648f) HIGH(123, 0.8218648f, 0.82078266f)
    HIGH(124, 0.82078266f, 0.81970483f) HIGH(125, 0.81970483f, 0.81863123f) HIGH(126, 0.81863123f, 0.8175618f) HIGH(127, 0.8175618f, 0.8164966f)
    HIGH(128, 0.8164966f, 0.8154355f) HIGH(129, 0.8154355f, 0.81437856f) HIGH(130, 0.81437856f, 0.8133257f) HIGH(131, 0.8133257f, 0.81227696f)
    HIGH(132, 0.81227696f, 0.8112322f) HIGH(133, 0.8112322f, 0.8101915f) HIGH(134, 0.8101915f, 0.8091548f) HIGH(135, 0.8091548f, 0.80812204f)
    HIGH(136, 0.80812204f, 0.80709326f) HIGH(137, 0.80709326f, 0.80606836f) HIGH(138, 0.80606836f, 0.8050474f) HIGH(139, 0.8050474f, 0.80403024f)
    HIGH(140, 0.80403024f, 0.80301696f) HIGH(141, 0.80301696f, 0.80200756f) HIGH(142, 0.80200756f, 0.8010019f) HIGH(143, 0.8010019f, 0.8f)
    HIGH(144, 0.8f, 0.7990019f) HIGH(145, 0.7990019f, 0.7980075f) HIGH(146, 0.7980075f, 0.7970168f) HIGH(147, 0.7970168f, 0.79602975f)
    HIGH(148, 0.79602975f, 0.7950464f) HIGH(149, 0.7950464f, 0.79406667f) HIGH(150, 0.79406667f, 0.7930906f) HIGH(151, 0.7930906f, 0.792118f)
    HIGH(152, 0.792118f, 0.7911491f) HIGH(153, 0.7911491f, 0.79018366f) HIGH(154, 0.79018366f, 0.7892218f) HIGH(155, 0.7892218f, 0.78826344f)
    HIGH(156, 0.78826344f, 0.7873085f) HIGH(157, 0.7873085f, 0.7863571f) HIGH(158, 0.7863571f, 0.7854091f) HIGH(159, 0.7854091f, 0.78446454f)
    HIGH(160, 0.78446454f, 0.7835234f) HIGH(161, 0.7835234f, 0.78258556f) HIGH(162, 0.78258556f, 0.78165114f) HIGH(163, 0.78165114f, 0.78072006f)
    HIGH(164, 0.78072006f, 0.7797923f) HIGH(165, 0.7797923f, 0.77886784f) HIGH(166, 0.77886784f, 0.77794665f) HIGH(167, 0.77794665f, 0.7770287f)
    HIGH(168, 0.7770287f, 0.776114f) HIGH(169, 0.776114f, 0.7752025f) HIGH(170, 0.7752025f, 0.77429426f) HIGH(171, 0.77429426f, 0.7733892f)
    HIGH(172, 0.7733892f, 0.7724873f) HIGH(173, 0.7724873f, 0.7715885f) HIGH(174, 0.7715885f, 0.7706929f) HIGH(175, 0.7706929f, 0.76980036f)
    HIGH(176, 0.76980036f, 0.76891094f) HIGH(177, 0.76891094f, 0.76802456f) HIGH(178, 0.76802456f, 0.7671413f) HIGH(179, 0.7671413f, 0.76626104f)
    HIGH(180, 0.76626104f, 0.7653838f) HIGH(181, 0.7653838f, 0.76450956f) HIGH(182, 0.76450956f, 0.7636383f) HIGH(183, 0.7636383f, 0.76277006f)
    HIGH(184, 0.76277006f, 0.7619048f) HIGH(185, 0.7619048f, 0.7610424f) HIGH(186, 0.7610424f, 0.7601829f) HIGH(187, 0.7601829f, 0.7593264f)
    HIGH(188, 0.7593264f, 0.75847274f) HIGH(189, 0.75847274f, 0.75762194f) HIGH(190, 0.75762194f, 0.756774f) HIGH(191, 0.756774f, 0.75592893f)
    HIGH(192, 0.75592893f, 0.75508666f) HIGH(193, 0.75508666f, 0.75424725f) HIGH(194, 0.75424725f, 0.7534106f) HIGH(195, 0.7534106f, 0.7525767f)
    HIGH(196, 0.7525767f, 0.7517456f) HIGH(197, 0.7517456f, 0.7509172f) HIGH(198, 0.7509172f, 0.75009155f) HIGH(199, 0.75009155f, 0.74926865f)
    HIGH(200, 0.74926865f, 0.74844843f) HIGH(201, 0.74844843f, 0.7476309f) HIGH(202, 0.7476309f, 0.74681604f) HIGH(203, 0.74681604f, 0.74600387f)
    HIGH(204, 0.74600387f, 0.7451943f) HIGH(205, 0.7451943f, 0.7443874f) HIGH(206, 0.7443874f, 0.7435831f) HIGH(207, 0.7435831f, 0.74278134f)
    HIGH(208, 0.74278134f, 0.7419822f) HIGH(209, 0.7419822f, 0.74118567f) HIGH(210, 0.74118567f, 0.7403917f) HIGH(211, 0.7403917f, 0.73960024f)
    HIGH(212, 0.73960024f, 0.7388114f) HIGH(213, 0.7388114f, 0.73802495f) HIGH(214, 0.73802495f, 0.7372411f) HIGH(215, 0.7372411f, 0.7364597f)
    HIGH(216, 0.7364597f, 0.73568076f) HIGH(217, 0.73568076f, 0.73490435f) HIGH(218, 0.73490435f, 0.7341303f) HIGH(219, 0.7341303f, 0.7333588f)
    HIGH(220, 0.7333588f, 0.73258966f) HIGH(221, 0.73258966f, 0.73182297f) HIGH(222, 0.73182297f, 0.73105866f) HIGH(223, 0.73105866f, 0.73029673f)
    HIGH(224, 0.73029673f, 0.7295372f) HIGH(225, 0.7295372f, 0.72878003f) HIGH(226, 0.72878003f, 0.7280252f) HIGH(227, 0.7280252f, 0.72727275f)
    HIGH(228, 0.72727275f, 0.72652256f) HIGH(229, 0.72652256f, 0.72577477f) HIGH(230, 0.72577477f, 0.72502923f) HIGH(231, 0.72502923f, 0.72428596f)
    HIGH(232, 0.72428596f, 0.723545f) HIGH(233, 0.723545f, 0.72280633f) HIGH(234, 0.72280633f, 0.7220699f) HIGH(235, 0.7220699f, 0.7213357f)
    HIGH(236, 0.7213357f, 0.72060376f) HIGH(237, 0.72060376f, 0.719874f) HIGH(238, 0.719874f, 0.71914655f) HIGH(239, 0.71914655f, 0.7184212f)
    HIGH(240, 0.7184212f, 0.7176981f) HIGH(241, 0.7176981f, 0.7169771f) HIGH(242, 0.7169771f, 0.71625835f) HIGH(243, 0.71625835f, 0.7155418f)
    HIGH(244, 0.7155418f, 0.7148273f) HIGH(245, 0.7148273f, 0.71411496f) HIGH(246, 0.71411496f, 0.7134047f) HIGH(247, 0.7134047f, 0.7126967f)
    HIGH(248, 0.7126967f, 0.71199065f) HIGH(249, 0.71199065f, 0.7112868f) HIGH(250, 0.7112868f, 0.71058494f) HIGH(251, 0.71058494f, 0.7098852f)
    HIGH(252, 0.7098852f, 0.7091875f) HIGH(253, 0.7091875f, 0.7084919f) HIGH(254, 0.7084919f, 0.7077983f) HIGH(255, 0.7077983f, 0.70710677f)
};
static float a1 = 0.47f, a2 = 1.47f;        /* nothing uses them. Our guess: for x near 1, a2 - a1 * x is nearly 1 / root(x) */

/* The five that multiply a vector by a matrix (what each means: d3dxmath.cpp, "Vectors of two numbers"). All go the same way: eax the vector, edx the matrix, whose rows are 16 bytes long, ecx the result. The first
 * number of the vector is multiplied by the first row, all columns at once; then the products with the next row are added to these sums, and so on; and only at the end is anything stored, so pOut may be pV */
D3DXVECTOR4 *WINAPI x86_D3DXVec2Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    __asm {
        mov     eax, pV
        mov     edx, pM
        mov     ecx, pOut

        fld     dword ptr [eax]         ; x * first row; the sums lie in the order x, y, z, w when they are done
        fmul    dword ptr [edx]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 8]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 4]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 12]
        fxch    st(3)

        fld     dword ptr [eax + 4]     ; + y * second row
        fmul    dword ptr [edx + 16]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 24]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 20]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 28]
        fxch    st(3)

        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st

        fld     dword ptr [edx + 48]    ; + fourth row
        faddp   st(1), st
        fld     dword ptr [edx + 52]
        faddp   st(2), st
        fld     dword ptr [edx + 56]
        faddp   st(3), st
        fld     dword ptr [edx + 60]
        faddp   st(4), st

        fstp    dword ptr [ecx]
        fstp    dword ptr [ecx + 4]
        fstp    dword ptr [ecx + 8]
        fstp    dword ptr [ecx + 12]
    }
    return pOut;
}

D3DXVECTOR2 *WINAPI x86_D3DXVec2TransformNormal(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    __asm {
        mov     eax, pV
        mov     edx, pM
        mov     ecx, pOut

        fld     dword ptr [eax]
        fmul    dword ptr [edx]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 4]
        fxch    st(1)

        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 16]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 20]
        fxch    st(1)

        faddp   st(2), st
        faddp   st(2), st

        fstp    dword ptr [ecx]
        fstp    dword ptr [ecx + 4]
    }
    return pOut;
}

D3DXVECTOR4 *WINAPI x86_D3DXVec3Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
{
    __asm {
        mov     eax, pV
        mov     edx, pM
        mov     ecx, pOut

        fld     dword ptr [eax]         ; x * first row
        fmul    dword ptr [edx]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 8]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 4]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 12]
        fxch    st(3)

        fld     dword ptr [eax + 4]     ; + y * second row
        fmul    dword ptr [edx + 16]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 24]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 20]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 28]
        fxch    st(3)

        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st

        fld     dword ptr [eax + 8]     ; + z * third row
        fmul    dword ptr [edx + 32]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 40]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 36]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 44]
        fxch    st(3)

        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st

        fld     dword ptr [edx + 48]    ; + fourth row
        faddp   st(1), st
        fld     dword ptr [edx + 52]
        faddp   st(2), st
        fld     dword ptr [edx + 56]
        faddp   st(3), st
        fld     dword ptr [edx + 60]
        faddp   st(4), st

        fstp    dword ptr [ecx]
        fstp    dword ptr [ecx + 4]
        fstp    dword ptr [ecx + 8]
        fstp    dword ptr [ecx + 12]
    }
    return pOut;
}

D3DXVECTOR3 *WINAPI x86_D3DXVec3TransformNormal(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
{
    __asm {
        mov     eax, pV
        mov     edx, pM
        mov     ecx, pOut

        fld     dword ptr [eax]
        fmul    dword ptr [edx]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 4]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 8]
        fxch    st(2)

        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 16]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 20]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 24]
        fxch    st(2)

        faddp   st(3), st
        faddp   st(3), st
        faddp   st(3), st

        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 32]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 36]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 40]
        fxch    st(2)

        faddp   st(3), st
        faddp   st(3), st
        faddp   st(3), st

        fstp    dword ptr [ecx]
        fstp    dword ptr [ecx + 4]
        fstp    dword ptr [ecx + 8]
    }
    return pOut;
}

D3DXVECTOR4 *WINAPI x86_D3DXVec4Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV, const D3DXMATRIX *pM)
{
    __asm {
        mov     eax, pV
        mov     edx, pM
        mov     ecx, pOut

        fld     dword ptr [eax]         ; x * first row
        fmul    dword ptr [edx]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 8]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 4]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 12]
        fxch    st(3)

        fld     dword ptr [eax + 4]     ; + y * second row
        fmul    dword ptr [edx + 16]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 24]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 20]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 28]
        fxch    st(3)

        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st

        fld     dword ptr [eax + 8]     ; + z * third row
        fmul    dword ptr [edx + 32]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 40]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 36]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 44]
        fxch    st(3)

        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st

        fld     dword ptr [eax + 12]    ; + w * fourth row
        fmul    dword ptr [edx + 48]
        fld     dword ptr [eax + 12]
        fmul    dword ptr [edx + 56]
        fld     dword ptr [eax + 12]
        fmul    dword ptr [edx + 52]
        fld     dword ptr [eax + 12]
        fmul    dword ptr [edx + 60]
        fxch    st(3)

        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st

        fstp    dword ptr [ecx]
        fstp    dword ptr [ecx + 4]
        fstp    dword ptr [ecx + 8]
        fstp    dword ptr [ecx + 12]
    }
    return pOut;
}

/* 1 / root(x) from the table. x is 2^(2n) * m with m from 0.5 to 2: the lowest bit of its exponent and the eight highest of its fraction choose the piece, the line gives 1 / root(m), and the exponent of the factor 2^-n is
 * worked out as a whole number. Nothing in the library calls it; x86_D3DXVec3Normalize has the same steps in itself */
__declspec(naked) float __fastcall TableInvSqrt(float value)
{
    __asm {
        mov     eax, [esp + 4]
        push    ecx
        mov     ecx, eax
        shr     ecx, 12                         ; the piece: eight bytes of table for each
        and     eax, 0x00ffffff
        and     ecx, 0xff8
        or      eax, 0x3f000000                 ; m
        push    eax
        fld     dword ptr [esp]
        fmul    dword ptr invSqrtTab[ecx]
        mov     eax, 0xbeffffff
        sub     eax, [esp + 12]
        fadd    dword ptr invSqrtTab[ecx + 4]
        shr     eax, 1
        and     eax, 0xff800000                 ; the factor
        mov     [esp], eax
        fmul    dword ptr [esp]
        pop     ecx
        pop     ecx
        ret     4
    }
}

/* pOut = pV with a length of 1. The root comes from the table, so the result is less exact than in the C version, and lengths whose square lies within 0.00001 of 1 are left as they are. Only an exact 0 counts as no
 * length and gives 0 */
D3DXVECTOR3 *WINAPI x86_D3DXVec3Normalize(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV)
{
    float fNorm, fTemp;

    __asm {
        mov     ecx, pOut
        mov     edx, pV

        fld     dword ptr [edx]                 ; x * x + y * y + z * z
        fmul    dword ptr [edx]
        fld     dword ptr [edx + 4]
        fmul    dword ptr [edx + 4]
        fld     dword ptr [edx + 8]
        fmul    dword ptr [edx + 8]
        fxch    st(2)
        faddp   st(1), st
        faddp   st(1), st
        fst     fNorm

        mov     eax, fNorm
        test    eax, eax
        jnz     not_zero

        ffree   st(0)
        mov     [ecx], eax                      ; no length: 0, 0, 0
        mov     [ecx + 4], eax
        mov     [ecx + 8], eax
        jmp     done

not_zero:
        fld1
        fsubp   st(1), st
        fstp    fTemp
        mov     eax, fTemp
        and     eax, 0x7fffffff                 ; without the sign
        cmp     eax, 0x3727c5ac                 ; the bits of 0.00001; those of two positive floats compare like the floats
        jg      scale

        cmp     ecx, edx                        ; its length is 1 already
        je      done
        mov     eax, [edx]
        mov     [ecx], eax
        mov     eax, [edx + 4]
        mov     [ecx + 4], eax
        mov     eax, [edx + 8]
        mov     [ecx + 8], eax
        jmp     done

scale:
        mov     eax, fNorm                      ; as TableInvSqrt
        mov     edi, eax
        shr     edi, 12
        and     eax, 0x00ffffff
        and     edi, 0xff8
        or      eax, 0x3f000000
        mov     fTemp, eax
        fld     fTemp
        fmul    dword ptr invSqrtTab[edi]
        mov     eax, 0xbeffffff
        sub     eax, fNorm
        fadd    dword ptr invSqrtTab[edi + 4]
        shr     eax, 1
        and     eax, 0xff800000
        mov     fTemp, eax
        fmul    fTemp

        fld     dword ptr [edx]
        fmul    st, st(1)
        fld     dword ptr [edx + 4]
        fmul    st, st(2)
        fld     dword ptr [edx + 8]
        fmul    st, st(3)
        fxch    st(2)
        fstp    dword ptr [ecx]
        fstp    dword ptr [ecx + 4]
        fstp    dword ptr [ecx + 8]
        fstp    st(0)
        jmp     done                            ; leads to the next line; it stands in the library
done:
    }
    return pOut;
}

/* Out = M1 * M2. If pOut is pM2 alone, each column of M2 is loaded before its place is written over; else each row of M1. Where both are pOut, M2 is copied first */
D3DXMATRIX *WINAPI x86_D3DXMatrixMultiply(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2)
{
    D3DXMATRIX Copy;

    if (pM2 == pOut) {
        if (pM1 != pOut) {
            __asm {
                mov     ebx, pOut
                mov     ecx, pM1
                mov     edx, pM2
                mov     edi, -4                         ; counts the columns of M2
next_column:
                mov     esi, -16                        ; counts the rows of M1, four numbers each
                fld     dword ptr [edx + edi * 4 + 16]
                fld     dword ptr [edx + edi * 4 + 32]
                fld     dword ptr [edx + edi * 4 + 48]
                fld     dword ptr [edx + edi * 4 + 64]
next_row:
                fld     st(3)
                fmul    dword ptr [ecx + esi * 4 + 64]
                fld     st(3)
                fmul    dword ptr [ecx + esi * 4 + 68]
                fld     st(3)
                fmul    dword ptr [ecx + esi * 4 + 72]
                fld     st(3)
                fmul    dword ptr [ecx + esi * 4 + 76]
                fxch    st(3)
                faddp   st(1), st
                fxch    st(2)
                faddp   st(1), st
                faddp   st(1), st
                fstp    dword ptr [ebx + esi * 4 + 64]
                add     esi, 4
                jnz     next_row

                ffree   st(3)
                ffree   st(2)
                ffree   st(1)
                ffree   st(0)
                lea     ebx, [ebx + 4]
                inc     edi
                jnz     next_column
            }
            return pOut;
        }
        Copy = *pM2;
        pM2 = &Copy;
    }

    __asm {
        mov     ebx, pOut
        mov     ecx, pM1
        mov     edx, pM2
        mov     edi, -4                                 ; counts the rows of M1
next_row_1:
        mov     esi, -4                                 ; counts the columns of M2
        fld     dword ptr [ecx]
        fld     dword ptr [ecx + 4]
        fld     dword ptr [ecx + 8]
        fld     dword ptr [ecx + 12]
next_column_1:
        fld     st(3)
        fmul    dword ptr [edx + esi * 4 + 16]
        fld     st(3)
        fmul    dword ptr [edx + esi * 4 + 32]
        fld     st(3)
        fmul    dword ptr [edx + esi * 4 + 48]
        fld     st(3)
        fmul    dword ptr [edx + esi * 4 + 64]
        fxch    st(3)
        faddp   st(1), st
        fxch    st(2)
        faddp   st(1), st
        faddp   st(1), st
        fstp    dword ptr [ebx + esi * 4 + 16]
        inc     esi
        jnz     next_column_1

        ffree   st(3)
        ffree   st(2)
        ffree   st(1)
        ffree   st(0)
        lea     ecx, [ecx + 16]
        lea     ebx, [ebx + 16]
        inc     edi
        jnz     next_row_1
    }
    return pOut;
}

/* The same with rows and columns of the answer exchanged */
D3DXMATRIX *WINAPI x86_D3DXMatrixMultiplyTranspose(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2)
{
    D3DXMATRIX Temp;
    D3DXMATRIX *pM = (pOut == pM1 || pOut == pM2) ? &Temp : pOut;

    __asm {
        mov     eax, pM
        mov     ecx, pM1
        mov     edx, pM2
        mov     edi, -4                                 ; counts the rows of M1
next_row:
        mov     esi, -4                                 ; counts the columns of M2
        lea     ebx, [eax + edi * 4 + 16]
        fld     dword ptr [ecx]
        fld     dword ptr [ecx + 4]
        fld     dword ptr [ecx + 8]
        fld     dword ptr [ecx + 12]
next_column:
        fld     st(3)
        fmul    dword ptr [edx + esi * 4 + 16]
        fld     st(3)
        fmul    dword ptr [edx + esi * 4 + 32]
        fld     st(3)
        fmul    dword ptr [edx + esi * 4 + 48]
        fld     st(3)
        fmul    dword ptr [edx + esi * 4 + 64]
        fxch    st(3)
        faddp   st(1), st
        fxch    st(2)
        faddp   st(1), st
        faddp   st(1), st
        fstp    dword ptr [ebx]
        lea     ebx, [ebx + 16]
        inc     esi
        jnz     next_column

        ffree   st(3)
        ffree   st(2)
        ffree   st(1)
        ffree   st(0)
        lea     ecx, [ecx + 16]
        inc     edi
        jnz     next_row
    }

    if (pM != pOut)
        *pOut = *pM;
    return pOut;
}

/* Puts the eight functions of this file into the table. The other places stay as they are, with the functions in C */
void x86_D3DXInitFastTable(D3DXFASTTABLE *pTable)
{
    pTable->pfnVec2Transform = x86_D3DXVec2Transform;
    pTable->pfnVec3Transform = x86_D3DXVec3Transform;
    pTable->pfnVec4Transform = x86_D3DXVec4Transform;
    pTable->pfnMatrixMultiply = x86_D3DXMatrixMultiply;
    pTable->pfnMatrixMultiplyTranspose = x86_D3DXMatrixMultiplyTranspose;
    pTable->pfnVec2TransformNormal = x86_D3DXVec2TransformNormal;
    pTable->pfnVec3TransformNormal = x86_D3DXVec3TransformNormal;
    pTable->pfnVec3Normalize = x86_D3DXVec3Normalize;
}
