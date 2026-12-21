#pragma once

//-----------------------------------------------------------------------------

// The HKCU Run entry of the running exe. The first launch enables it, later launches keep its path current

namespace autostart
{
	// appName names the Run entry and the app's own key (HKCU\Software\<appName>); a literal
	void initialize ( const wchar_t* appName );

	[[ nodiscard ]] bool isEnabled ();
	void setEnabled ( bool enabled );
}
//-----------------------------------------------------------------------------
