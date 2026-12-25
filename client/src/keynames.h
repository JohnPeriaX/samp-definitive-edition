#pragma once

#include <string>

// "~k~~CONVERSATION_YES~" in a text of the server is a key: the one SA's default keyboard controls give that action.
namespace sampde::keynames {

const char* of(const std::string& action);  // null: SA has no such action

// The text with the keys' names in it. samp.dll does this to the lines a server writes into the chat and to its 3D texts,
// never to what players write; an action that SA does not know stays as it is written.
std::string insert(const std::string& text);

}  // namespace sampde::keynames
