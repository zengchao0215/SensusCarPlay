// QML sends these through probe(int). The host includes this file as C++.
// Keep each action a plain integer declaration, compatible with Qt 5.1.
var Connect = 1;
var SaveReport = 2;
var Stop = 3;
var ClearData = 4;
var WirelessTest = 5;
var CopyPrograms = 6;
var EnableAutoStart = 7;
var DisableAutoStart = 8;
var MediaOutput = 9;
var LegacyOutput = 10;

var EnableLiveTile = 14;
var DisableLiveTile = 15;

var ShowSettings = 18;
var HideSettings = 19;

// The map on the driver display only, and CarPlay on this screen all the same (only.h)
var EnableMapOnly = 23;
var DisableMapOnly = 24;
var ShowCarPlay = 25;

var ThemeAuto = 20;
var ThemeLight = 21;
var ThemeDark = 22;

// Driver display settings follow cluster.h. The low four bits carry the choice.
var DriverDisplay = 0x100;
var MapView = DriverDisplay + 0*16;
var MapSide = DriverDisplay + 1*16;
var MapEta = DriverDisplay + 2*16;
var MapSize = DriverDisplay + 3*16;
var MapZoom = DriverDisplay + 4*16;
var Song = DriverDisplay + 5*16;
var MapPlace = DriverDisplay + 8*16;
var TextSize = DriverDisplay + 9*16;
var Lanes = DriverDisplay + 10*16;
// Kept with them, as the phone is told it at the same moment (General)
var WheelSide = DriverDisplay + 11*16;

// The low 24 bits carry one finger report.
var Touch = 0x1000000;
