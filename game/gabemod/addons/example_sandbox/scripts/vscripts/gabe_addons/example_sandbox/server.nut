function OnAddonStart()
{
    AddonGreeting();
    printl("[Example Sandbox] Server started.");
}
function OnAddonThink()
{
    // Optional: called approximately four times per second.
}
function OnAddonEnd()
{
    printl("[Example Sandbox] Server stopped.");
}
