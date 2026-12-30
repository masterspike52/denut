#pragma once

#include <atomic>
#include <cstdint>

class MultiplayerObject;

struct NetObjLinkNode
{
    NetObjLinkNode* next;     // 0x00, the next; the list's own node ends it
    NetObjLinkNode* previous; // 0x04, the previous
};

// The links that follow a net object (vtable 0x8211A83C, 16 bytes in the game, at its 0x68); lock is a spin lock.
struct NetObjLinkList
{
    NetObjLinkList() : head{&head, &head}, lock(0) {}
    virtual ~NetObjLinkList(); // 0x8236A930, leaves each link in no list
    NetObjLinkList(const NetObjLinkList&) = delete;
    NetObjLinkList& operator=(const NetObjLinkList&) = delete;

    MultiplayerObject* Owner(); // inlined: the net object it's in, 0x68 before it

    NetObjLinkNode head; // 0x04, its own node
    std::atomic<uint32_t> lock; // 0x0C
};

struct NetObjLink;
void NetObjLink_Unlink(NetObjLink* link);                       // 0x824DB5A0, unlinks it
void NetObjLink_SetList(NetObjLink* link, NetObjLinkList* list); // 0x824DB620

// Follows a net object: its list goes null once the object is gone. 12 bytes in the game.
struct NetObjLink : NetObjLinkNode
{
    NetObjLink() : NetObjLinkNode{this, this} {}
    explicit NetObjLink(NetObjLinkList* list) : NetObjLink()
    {
        NetObjLink_SetList(this, list);
    }
    NetObjLink(const NetObjLink& other) : NetObjLink(other.list) {}
    NetObjLink& operator=(const NetObjLink& other)
    {
        NetObjLink_SetList(this, other.list);
        return *this;
    }
    ~NetObjLink() { NetObjLink_Unlink(this); }

    // The net object it follows, or null.
    MultiplayerObject* Owner() const { return this->list ? this->list->Owner() : nullptr; }

    NetObjLinkList* list = nullptr; // 0x08, the list it's in
};
