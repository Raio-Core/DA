using System;
using UnrealEngine.Gauntlet;

namespace DA.Gauntlet
{
    public class DACombatTest : GauntletTest
    {
        public override void RunTest()
        {
            // Launch game with combat test map
            LaunchGame("-map=/Game/Variant_Combat/Lvl_Combat");

            // Wait for level load
            WaitForLevelLoad("Lvl_Combat", 30);

            // Spawn player character
            var Player = SpawnPlayer("BP_CombatCharacter");

            // Test: Basic combat loop
            for (int i = 0; i < 5; i++)
            {
                MoveTo(Player, "Enemy_01");
                PressKey(Player, "LeftMouseButton", 0.5f);
                Wait(1.0f);
                Assert.HealthReduced("Enemy_01", 15.0f, 5.0f);
            }

            // Test: Dodge
            PressKey(Player, "SpaceBar");
            Wait(0.5f);
            Assert.State(Player, "Dodging");

            // Capture metrics
            CapturePerfStats("Combat_5Enemy");
            CaptureScreenshot("Combat_Finish");
        }
    }
}
