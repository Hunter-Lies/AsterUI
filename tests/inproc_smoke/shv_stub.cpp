// Minimal ScriptHookV.dll stand-in so the ASI can be smoke-tested outside
// GTA V. Only the two imports the ASI links against are provided.
__declspec(dllexport) void presentCallbackRegister(void (*cb)(void*)) { (void)cb; }
__declspec(dllexport) void presentCallbackUnregister(void (*cb)(void*)) { (void)cb; }
