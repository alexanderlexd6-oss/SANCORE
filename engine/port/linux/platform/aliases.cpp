// Functions the matching build gave another function's code (config/aliases/, until #4873: a name of the game's,
// linked to the label of a function it shares an address with). The port has no labels, so each is a call to the function whose
// code it is. The ones the port's link asks for:
//  - CPed::GetWantedLevel is CPlayerPed::GetWantedLevel (41be60, once config/aliases/Game/Core/Crime.csv);
//  - CMessages::AddMessage's GxtChar overload is the char one (69f0b0, once config/aliases/Game/Control/phones.csv): PC's
//    text is 8-bit, phones.cpp's strings are only typed GxtChar.
// (CAEMP3BankLoader's constructor and destructor were here too, until #4819 defined them in the game's own source.)
#include "Peds/PlayerPed.h"
#include "Text/messages.h"

Int32 CPed::GetWantedLevel() { return static_cast<CPlayerPed *>(this)->GetWantedLevel(); }

void CMessages::AddMessage(GxtChar *pText, UInt32 Duration, UInt16 Colour, bool bAddToPrevBriefs)
{
    AddMessage((char *)pText, Duration, Colour, bAddToPrevBriefs);
}

