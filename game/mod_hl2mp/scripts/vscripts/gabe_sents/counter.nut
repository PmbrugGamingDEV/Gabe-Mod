// Each gabe_sent has its own entity script scope.
uses <- 0;
function OnGabeSpawn()
{
    printl("[SENT] Counter initialized");
}
function OnGabeUse()
{
    uses += 1;
    printl("[SENT] Counter uses: " + uses);
}
