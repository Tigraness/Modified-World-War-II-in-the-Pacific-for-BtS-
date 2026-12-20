## WWII in the Pacific+ (Tigranes, build 30): extra icons on tech cards for rules that live in the DLL.
##
## Tigran (20 Dec 2026): "I dont like when tech card is so empty." Aerial Mining showed no icons, because both of
## its effects (the Lay Mines mission for bombers, destroyers sweeping 2 mines) come from the DLL, not the XML.
## The tech screen (CvTechChooser.py) draws one icon per entry below after the stock icons, with the hover text
## from CvGameUtils.getWidgetHelp. Display only: no gameplay effect.
##
## To add an icon: append (tech type, button art, hover text key). Keep the order; iData1 is the index.
## Cost: the table is turned into a dict once; each tech card then does one dict lookup when the screen opens.

from CvPythonExtensions import *

gc = CyGlobalContext()

# iData1 of the WIDGET_PYTHON icons = WIDGET_BASE + index in TECH_ICONS
WIDGET_BASE = 7300

TECH_ICONS = (
	("TECH_WW2_AERIAL_MINING", "Art/Interface/Buttons/WW2/LayMines.dds", "TXT_KEY_WW2_TECH_ICON_LAY_MINES"),
	("TECH_WW2_AERIAL_MINING", "Art/Interface/Buttons/WW2/SweepMines.dds", "TXT_KEY_WW2_TECH_ICON_SWEEP_TWO"),
)

g_iconsByTech = None

def getIcons(iTech):
	"List of (iData1, button) for the tech with index iTech; empty for most techs."
	global g_iconsByTech
	if g_iconsByTech is None:
		g_iconsByTech = {}
		for iIndex in range(len(TECH_ICONS)):
			szTech, szButton, szKey = TECH_ICONS[iIndex]
			eTech = gc.getInfoTypeForString(szTech)
			if eTech >= 0:
				g_iconsByTech.setdefault(eTech, []).append((WIDGET_BASE + iIndex, szButton))
	return g_iconsByTech.get(iTech, [])

def getHelp(iData1):
	"Hover text for one of these icons, or u'' if iData1 is not one of them."
	iIndex = iData1 - WIDGET_BASE
	if iIndex < 0 or iIndex >= len(TECH_ICONS):
		return u""
	return CyTranslator().getText(TECH_ICONS[iIndex][2], ())
