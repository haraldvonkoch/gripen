#include "Game/GripenBases.h"

namespace GripenBases
{
	const TArray<FGripenBase>& All()
	{
		// Names use \u escapes for Swedish letters so the source stays plain ASCII.
		static const TArray<FGripenBase> Bases = {
			{ FName(TEXT("escf")), TEXT("Malmen"),                         58.4024, 15.5257,  14.0, 2000, false },
			{ FName(TEXT("essl")), TEXT("Link\u00F6ping/Saab"),            58.4062, 15.6806, 113.0, 2130, false },
			{ FName(TEXT("essv")), TEXT("Visby"),                          57.6628, 18.3462,  31.0, 2000, false },
			{ FName(TEXT("essp")), TEXT("Norrk\u00F6ping"),                58.5861, 16.2390,  92.0, 2200, false },
			{ FName(TEXT("eskn")), TEXT("Skavsta"),                        58.7886, 16.9122,  78.0, 2878, false },
			{ FName(TEXT("essb")), TEXT("Bromma"),                         59.3544, 17.9397, 118.0, 1668, false },
			{ FName(TEXT("essa")), TEXT("Arlanda"),                        59.6519, 17.9186,   8.0, 3301, false },
			{ FName(TEXT("esnq")), TEXT("Kiruna"),                         67.8220, 20.3368,  33.7, 2502, false },
			{ FName(TEXT("vsod")), TEXT("V\u00E4gbas S\u00F6derk\u00F6ping"), 58.4050, 16.3300, 170.0, 2000, true },
			{ FName(TEXT("vrom")), TEXT("V\u00E4gbas Roma"),               57.5300, 18.4900,  38.0, 1900, true },
			{ FName(TEXT("epwa")), TEXT("Warszawa"),                       52.1657, 20.9671, 113.0, 2800, false },
			{ FName(TEXT("eddb")), TEXT("Berlin"),                         52.3667, 13.5033,  67.0, 4000, false },
			{ FName(TEXT("ekch")), TEXT("K\u00F6penhamn"),                 55.6180, 12.6560,  42.0, 3600, false },
		};
		return Bases;
	}

	const FGripenBase& Find(FName Id)
	{
		for (const FGripenBase& B : All())
		{
			if (B.Id == Id)
			{
				return B;
			}
		}
		return All()[0];
	}
}
