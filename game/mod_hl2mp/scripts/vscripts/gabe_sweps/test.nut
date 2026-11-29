shots <- 0;
function Initialize() { printl("[SWEP] Script loaded"); }
function PrimaryAttack() { shots++; printl("[SWEP] Shots: " + shots); }
function SecondaryAttack() { printl("[SWEP] Alternate callback"); }
function Reload() { printl("[SWEP] Reload started"); }
