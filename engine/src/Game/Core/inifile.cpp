#include "inifile.h"
#include "Debug.h"
#include "FileMgr.h"
#include "../Control/carctrl.h"
#include "../Peds/population.h"
#include <stdio.h>

float CIniFile::PedNumberMultiplier = 1.0f;
float CIniFile::CarNumberMultiplier = 1.0f;

void CIniFile::LoadIniFile()
{
    s_native fid;

    CFileMgr::SetDir("");
    fid = CFileMgr::OpenFile("gta3.ini", "r");

    if (fid)
    {
        CFileMgr::ReadLine(fid, gString, 200);
        sscanf(gString, "%f", &PedNumberMultiplier);

        // Android has MAX(x, 0.5f) and MIN(x, 3.0f), which load x first: here the constant is loaded first, as when it's
        // written on the left
        if (0.5f > PedNumberMultiplier)
            PedNumberMultiplier = 0.5f;
        if (3.0f < PedNumberMultiplier)
            PedNumberMultiplier = 3.0f;

        CFileMgr::ReadLine(fid, gString, 200);
        sscanf(gString, "%f", &CarNumberMultiplier);

        if (0.5f > CarNumberMultiplier)
            CarNumberMultiplier = 0.5f;
        if (3.0f < CarNumberMultiplier)
            CarNumberMultiplier = 3.0f;

        CFileMgr::CloseFile(fid);
    }

    CPopulation::MaxNumberOfPedsInUse = 25;

    CCarCtrl::MaxNumberOfCarsInUse = 12;
}
