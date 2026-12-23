# The names the link needs that no object defines, as absolute symbols (the Makefile assembles this file):
# - at 0, those that only code the link strips refers to (the PC version's functions and variables, in the game's
#   functions behind PC-only branches, and a constructor the PS2 has no copy of);
# - gPDSPipelineRegistry, at its address: a name inside PS2PDSRegistry.cpp's gPDSPluginGlobals that its code reaches
#   as a symbol of its own (tools/progress.py counts its bytes as not done).
.globl "ApplyPanelDamageToCar__FUiP11CAutomobileb"
.set "ApplyPanelDamageToCar__FUiP11CAutomobileb", 0x00000000
.globl "CdStreamRemoveImages__Fv"
.set "CdStreamRemoveImages__Fv", 0x00000000
.globl "ControlsManager"
.set "ControlsManager", 0x00000000
.globl "CreateCustomObjPipe__23CCustomBuildingPipelineFv"
.set "CreateCustomObjPipe__23CCustomBuildingPipelineFv", 0x00000000
.globl "CreateCustomObjPipe__25CCustomBuildingDNPipelineFv"
.set "CreateCustomObjPipe__25CCustomBuildingDNPipelineFv", 0x00000000
.globl "D3DPoolsClear__Fv"
.set "D3DPoolsClear__Fv", 0x00000000
.globl "D3DPoolsSetEnabled__Fi"
.set "D3DPoolsSetEnabled__Fi", 0x00000000
.globl "DisableEffectsLoading__16CAEAudioHardwareFv"
.set "DisableEffectsLoading__16CAEAudioHardwareFv", 0x00000000
.globl "Exit__22CRealTimeShadowManagerFv"
.set "Exit__22CRealTimeShadowManagerFv", 0x00000000
.globl "Func4f2fb0__16CUserTracksStuffFv"
.set "Func4f2fb0__16CUserTracksStuffFv", 0x00000000
.globl "GetDirtMaterial__17CVehicleModelInfoFUi"
.set "GetDirtMaterial__17CVehicleModelInfoFUi", 0x00000000
.globl "GetIsKeyboardKeyJustDown__24CControllerConfigManagerF10RsKeyCodes"
.set "GetIsKeyboardKeyJustDown__24CControllerConfigManagerF10RsKeyCodes", 0x00000000
.globl "GetSkinTexture__11CPlayerSkinFPCc"
.set "GetSkinTexture__11CPlayerSkinFPCc", 0x00000000
.globl "InitUserDirectories__Fv"
.set "InitUserDirectories__Fv", 0x00000000
.globl "MessageLoop__Fv"
.set "MessageLoop__Fv", 0x00000000
.globl "NewMouseControllerState__4CPad"
.set "NewMouseControllerState__4CPad", 0x00000000
.globl "OldMouseControllerState__4CPad"
.set "OldMouseControllerState__4CPad", 0x00000000
.globl "PCTempMouseControllerState__4CPad"
.set "PCTempMouseControllerState__4CPad", 0x00000000
.globl "PauseAllSounds__16CAEAudioHardwareFv"
.set "PauseAllSounds__16CAEAudioHardwareFv", 0x00000000
.globl "ProcessMissionPackNewGame__12CMenuManagerFv"
.set "ProcessMissionPackNewGame__12CMenuManagerFv", 0x00000000
.globl "ProcessPCMenuOptions__12CMenuManagerFScUc"
.set "ProcessPCMenuOptions__12CMenuManagerFScUc", 0x00000000
.globl "RenderHorizon__7CCloudsFv"
.set "RenderHorizon__7CCloudsFv", 0x00000000
.globl "ResumeAllSounds__16CAEAudioHardwareFv"
.set "ResumeAllSounds__16CAEAudioHardwareFv", 0x00000000
.globl "ReturnRealTimeShadow__22CRealTimeShadowManagerFP15CRealTimeShadow"
.set "ReturnRealTimeShadow__22CRealTimeShadowManagerFP15CRealTimeShadow", 0x00000000
.globl "RtBMPImageWrite__FP7RwImagePCc"
.set "RtBMPImageWrite__FP7RwImagePCc", 0x00000000
.globl "RtPNGImageWrite__FP7RwImagePCc"
.set "RtPNGImageWrite__FP7RwImagePCc", 0x00000000
.globl "RwImageSetPixels"
.set "RwImageSetPixels", 0x00000000
.globl "SecuromStateDisplay__Fv"
.set "SecuromStateDisplay__Fv", 0x00000000
.globl "SetStreamFaderScalingFactor__16CAEAudioHardwareFf"
.set "SetStreamFaderScalingFactor__16CAEAudioHardwareFf", 0x00000000
.globl "ShutdownStencilShadows__Fv"
.set "ShutdownStencilShadows__Fv", 0x00000000
.globl "Terminate__16CAEAudioHardwareFv"
.set "Terminate__16CAEAudioHardwareFv", 0x00000000
.globl "Update__22CRealTimeShadowManagerFv"
.set "Update__22CRealTimeShadowManagerFv", 0x00000000
.globl "__ct__26CTaskComplexKillAllThreatsFUiUiUi"
.set "__ct__26CTaskComplexKillAllThreatsFUiUiUi", 0x00000000
.globl "__dl__9CBuildingFPv"
.set "__dl__9CBuildingFPv", 0x00000000
.globl "gPDSPipelineRegistry"
.set "gPDSPipelineRegistry", 0x00604A7C
.globl "g_realTimeShadowMan"
.set "g_realTimeShadowMan", 0x00000000
.globl "gamma"
.set "gamma", 0x00000000
.globl "isdigit"
.set "isdigit", 0x00000000
.globl "islower"
.set "islower", 0x00000000
.globl "isprint"
.set "isprint", 0x00000000
.globl "log"
.set "log", 0x00000000
.globl "pow"
.set "pow", 0x00000000
.globl "psAlwaysOnTop__Fi"
.set "psAlwaysOnTop__Fi", 0x00000000
.globl "psErrorMessage__FPCc"
.set "psErrorMessage__FPCc", 0x00000000
.globl "psGrabScreen__FP8RwCamera"
.set "psGrabScreen__FP8RwCamera", 0x00000000
.globl "psMouseSetPos__FP5RwV2d"
.set "psMouseSetPos__FP5RwV2d", 0x00000000
.globl "psMouseSetVisibility__Fi"
.set "psMouseSetVisibility__Fi", 0x00000000
.globl "psPathGetSeparator__Fv"
.set "psPathGetSeparator__Fv", 0x00000000
.globl "psPathnameCreate__FPCc"
.set "psPathnameCreate__FPCc", 0x00000000
.globl "psPathnameDestroy__FPc"
.set "psPathnameDestroy__FPc", 0x00000000
.globl "psTimer__Fv"
.set "psTimer__Fv", 0x00000000
.globl "psWarningMessage__FPCc"
.set "psWarningMessage__FPCc", 0x00000000
.globl "psWindowSetText__FPCc"
.set "psWindowSetText__FPCc", 0x00000000
.globl "setGamma__6CGammaFfb"
.set "setGamma__6CGammaFfb", 0x00000000
.globl "userTracksStuff"
.set "userTracksStuff", 0x00000000
