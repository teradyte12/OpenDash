#pragma once
#include <string>
#include <map>
#include <string_view>
#include "axmol/scene/Node.h"

// GJFriendRequest (GD 2.209 create(dict) RVA 0x26ba20). Offsets: +0x140 m_requestID (key 32), +0x144 m_accountID (key 33; list / user-info code overwrites it),
// +0x148 m_unusedToAccountID (34), +0x150 m_message (35, base64URL-decoded when non-empty), +0x170 m_uploadDate (37), +0x190 m_isRead, +0x191 (fReqI list flag).
// A CCNode as in GD (0x218ca0): the stored request is the object the screens get.
class GJFriendRequest : public ax::Node
{
public:
	int _requestID = 0;
	int _accountID = 0;
	int _unusedToAccountID = 0;
	std::string _message;
	std::string _uploadDate;
	bool _isRead = false;
	bool _isIgnored = false;   // GD +0x191: set by the list parse when the request came from the ignored list (fReqI)

	// create(dict): the server "key:value:..." string (same format as GJUserScore). Both autoreleased, as GD's create.
	static GJFriendRequest* createWithResponse(std::string_view backendResponse);
	static GJFriendRequest* create();
	static GJFriendRequest* createWithDict(const std::map<std::string, std::string, std::less<>>& dict);

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/GJFriendRequest.inc>
#endif
};
