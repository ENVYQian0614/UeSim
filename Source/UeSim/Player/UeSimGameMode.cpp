#include "UeSimGameMode.h"

#include "UeSimGo2Character.h"

AUeSimGameMode::AUeSimGameMode()
{
	DefaultPawnClass = AUeSimGo2Character::StaticClass();
}
