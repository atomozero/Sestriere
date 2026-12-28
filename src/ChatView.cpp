/*
 * Copyright 2025, Sestriere Authors
 * All rights reserved. Distributed under the terms of the MIT license.
 *
 * ChatView.cpp — Chat message display view implementation
 */

#include "ChatView.h"

#include <Bitmap.h>
#include <BitmapStream.h>
#include <Clipboard.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <MenuItem.h>
#include <NodeInfo.h>
#include <MessageRunner.h>
#include <Path.h>
#include <TranslatorRoster.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <Window.h>

#include <cstring>

#include "Constants.h"
#include "ContactManager.h"
#include "DatabaseManager.h"
#include "EmojiRenderer.h"
#include "GiphyClient.h"
#include "ImageCodec.h"
#include "ImageSession.h"
#include "MessageView.h"


static const uint32 kMsgCopyText = 'cpyt';


ChatView::ChatView(const char* name)
	:
	BListView(name, B_SINGLE_SELECTION_LIST),
	fContactManager(NULL),
	fCurrentContact(NULL),
	fCurrentContactName(""),
	fLoadedOffset(0),
	fHasOlderMessages(false),
	fGifAnimateRunner(NULL),
	fCurrentMessages(20)
{
}


ChatView::~ChatView()
{
	ClearMessages();
}


void
ChatView::AttachedToWindow()
{
	BListView::AttachedToWindow();

	// Light gray background for chat area
	SetViewColor(tint_color(ui_color(B_PANEL_BACKGROUND_COLOR), B_DARKEN_1_TINT));
}


void
ChatView::ScrollTo(BPoint where)
{
	BListView::ScrollTo(where);

	// When user scrolls to top, auto-load older messages
	if (where.y <= 1.0f && fHasOlderMessages && Window() != NULL)
		Window()->PostMessage(MSG_LOAD_OLDER_MESSAGES);
}


void
ChatView::FrameResized(float newWidth, float newHeight)
{
	// Recalculate all item heights for the new width —
	// text wrapping depends on view width, so heights change on resize
	BFont font;
	GetFont(&font);

	for (int32 i = 0; i < CountItems(); i++)
		ItemAt(i)->Update(this, &font);

	BListView::FrameResized(newWidth, newHeight);
	Invalidate();
}


void
ChatView::MouseDown(BPoint where)
{
	if (Window() == NULL)
		return;

	BMessage* current = Window()->CurrentMessage();
	int32 buttons = 0;
	if (current != NULL)
		current->FindInt32("buttons", &buttons);

	if (buttons & B_SECONDARY_MOUSE_BUTTON) {
		int32 index = IndexOf(where);
		if (index < 0) return;

		MessageView* item = dynamic_cast<MessageView*>(ItemAt(index));
		if (item == NULL) return;

		Select(index);

		BPopUpMenu* menu = new BPopUpMenu("context", false, false);

		BMessage* copyMsg = new BMessage(kMsgCopyText);
		copyMsg->AddInt32("index", index);
		menu->AddItem(new BMenuItem("Copy", copyMsg));

		// "Save Image" for completed image messages
		if (item->IsImageMessage()
			&& item->ImageState() == IMAGE_COMPLETE
			&& item->ImageBitmap() != NULL) {
			BMessage* saveMsg = new BMessage(MSG_IMAGE_SAVE_REQ);
			saveMsg->AddInt32("index", index);
			menu->AddItem(new BMenuItem("Save Image" B_UTF8_ELLIPSIS,
				saveMsg));
		}

		// React submenu with quick emoji (text labels for Haiku)
		BMenu* reactMenu = new BMenu("React");
		static const char* kQuickLabels[] = {
			"Thumbs Up", "Laugh", "Love",
			"Angry", "Sad", "Thumbs Down"
		};
		static const uint8 kQuickIndices[] = {
			0x3f, 0x02, 0x00, 0x05, 0x2d, 0x40
		};
		for (int r = 0; r < 6; r++) {
			BMessage* reactMsg = new BMessage(MSG_SEND_REACTION);
			reactMsg->AddInt32("index", index);
			reactMsg->AddInt8("emoji_idx", kQuickIndices[r]);
			reactMenu->AddItem(new BMenuItem(
				kQuickLabels[r], reactMsg));
		}
		reactMenu->SetTargetForItems(this);
		menu->AddItem(reactMenu);

		menu->AddSeparatorItem();
		BMessage* deleteMsg = new BMessage(MSG_DELETE_MESSAGE);
		deleteMsg->AddInt32("index", index);
		menu->AddItem(new BMenuItem("Delete", deleteMsg));

		menu->SetTargetForItems(this);

		ConvertToScreen(&where);
		menu->Go(where, true, true, true);
		return;
	}

	// Check for double-click on incoming message → quote reply
	if (buttons & B_PRIMARY_MOUSE_BUTTON) {
		int32 clicks = 1;
		if (current != NULL)
			current->FindInt32("clicks", &clicks);

		if (clicks == 2) {
			int32 index = IndexOf(where);
			if (index >= 0) {
				MessageView* item = dynamic_cast<MessageView*>(
					ItemAt(index));
				if (item != NULL && !item->IsOutgoing()
					&& item->SenderName()[0] != '\0') {
					BMessage msg(MSG_QUOTE_REPLY);
					msg.AddString("sender", item->SenderName());
					Window()->PostMessage(&msg);
					return;
				}
			}
		}
	}

	// Check for left-click on "X hops" link or image download
	if (buttons & B_PRIMARY_MOUSE_BUTTON) {
		int32 index = IndexOf(where);
		if (index >= 0) {
			MessageView* item = dynamic_cast<MessageView*>(ItemAt(index));
			if (item != NULL) {
				// Click on hops link
				if (item->HasClickableHops()
					&& item->HopsClickRect().Contains(where)) {
					BMessage msg(MSG_TRACE_PATH);
					msg.AddData("pubkey", B_RAW_TYPE,
						item->PubKeyPrefix(), kPubKeyPrefixSize);
					Window()->PostMessage(&msg);
					return;
				}
				// Click on pending image to download
				if (item->IsImageMessage()
					&& item->ImageState() == IMAGE_PENDING) {
					BMessage msg(MSG_IMAGE_FETCH_REQ);
					msg.AddUInt32("session_id", item->ImageSessionId());
					Window()->PostMessage(&msg);
					return;
				}
				// Click on voice play button
				if (item->IsVoiceMessage()
					&& item->PlayClickRect().Contains(where)) {
					BMessage msg(MSG_VOICE_PLAY_REQ);
					msg.AddUInt32("session_id",
						item->VoiceSessionId());
					Window()->PostMessage(&msg);
					return;
				}
			}
		}
	}

	BListView::MouseDown(where);
}


bool
ChatView::InitiateDrag(BPoint point, int32 index, bool wasSelected)
{
	MessageView* item = dynamic_cast<MessageView*>(ItemAt(index));
	if (item == NULL || !item->IsImageMessage()
		|| item->ImageState() != IMAGE_COMPLETE
		|| item->ImageBitmap() == NULL)
		return false;

	// Write bitmap to a temp PNG file
	BPath tempPath;
	find_directory(B_SYSTEM_TEMP_DIRECTORY, &tempPath);
	tempPath.Append("sestriere_drag.png");

	// Deep copy — BBitmapStream takes ownership and deletes on scope exit
	BBitmap* copy = new BBitmap(item->ImageBitmap());
	if (copy->InitCheck() != B_OK) {
		delete copy;
		return false;
	}
	BBitmapStream stream(copy);  // stream now owns copy
	BFile file(tempPath.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK)
		return false;  // stream destructor deletes copy

	BTranslatorRoster* roster = BTranslatorRoster::Default();
	if (roster->Translate(&stream, NULL, NULL, &file, B_PNG_FORMAT) != B_OK)
		return false;  // stream destructor deletes copy

	file.Unset();

	// Set MIME type
	BNode node(tempPath.Path());
	BNodeInfo info(&node);
	info.SetType("image/png");

	// Create drag message with file ref
	entry_ref ref;
	BEntry entry(tempPath.Path());
	entry.GetRef(&ref);

	BMessage dragMsg(B_SIMPLE_DATA);
	dragMsg.AddRef("refs", &ref);

	// Create a small drag bitmap (32x32 thumbnail)
	const BBitmap* src = item->ImageBitmap();
	float srcW = src->Bounds().Width() + 1;
	float srcH = src->Bounds().Height() + 1;
	float thumbSize = 48;
	float scale = std::min(thumbSize / srcW, thumbSize / srcH);
	float dstW = srcW * scale;
	float dstH = srcH * scale;
	BBitmap* thumb = new BBitmap(BRect(0, 0, dstW - 1, dstH - 1),
		B_RGBA32, true);
	if (thumb->InitCheck() != B_OK) {
		delete thumb;
		return false;
	}
	BView* drawView = new BView(thumb->Bounds(), "draw", 0, 0);
	thumb->AddChild(drawView);
	thumb->Lock();
	drawView->DrawBitmap(src, src->Bounds(), drawView->Bounds());
	drawView->Sync();
	thumb->Unlock();
	thumb->RemoveChild(drawView);
	delete drawView;

	DragMessage(&dragMsg, thumb, B_OP_ALPHA, BPoint(dstW / 2, dstH / 2));
	return true;
}


void
ChatView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case MSG_GIF_ANIMATE:
		{
			bool hasGifs = false;
			for (int32 i = 0; i < CountItems(); i++) {
				MessageView* mv = dynamic_cast<MessageView*>(ItemAt(i));
				if (mv != NULL && mv->IsGifMessage()
					&& mv->GifFrameCount() > 1) {
					hasGifs = true;
					int32 oldFrame = mv->CurrentGifFrame();
					mv->AdvanceGifFrame();
					if (mv->CurrentGifFrame() != oldFrame)
						InvalidateItem(i);
				}
			}
			if (!hasGifs) {
				delete fGifAnimateRunner;
				fGifAnimateRunner = NULL;
			}
			break;
		}

		case MSG_EMOJI_LOADED:
		{
			// An emoji bitmap was downloaded — repaint all items
			Invalidate();
			break;
		}

		case MSG_IMAGE_SAVE_REQ:
		{
			// Forward to MainWindow with the bitmap pointer
			int32 index;
			if (message->FindInt32("index", &index) != B_OK)
				break;
			MessageView* item = dynamic_cast<MessageView*>(ItemAt(index));
			if (item == NULL || item->ImageBitmap() == NULL)
				break;
			BMessage fwd(MSG_IMAGE_SAVE_REQ);
			fwd.AddPointer("bitmap", item->ImageBitmap());
			Window()->PostMessage(&fwd);
			break;
		}

		case MSG_SEND_REACTION:
		{
			int32 index;
			int8 emojiIdx;
			if (message->FindInt32("index", &index) != B_OK
				|| message->FindInt8("emoji_idx", &emojiIdx) != B_OK)
				break;
			MessageView* item = dynamic_cast<MessageView*>(ItemAt(index));
			if (item == NULL)
				break;
			// Forward to MainWindow
			BMessage fwd(MSG_SEND_REACTION);
			fwd.AddUInt32("timestamp", item->Timestamp());
			fwd.AddString("text", item->Text());
			fwd.AddInt8("emoji_idx", emojiIdx);
			fwd.AddBool("is_outgoing", item->IsOutgoing());
			Window()->PostMessage(&fwd);
			break;
		}

		case MSG_DELETE_MESSAGE:
		{
			int32 index;
			if (message->FindInt32("index", &index) != B_OK)
				break;
			MessageView* item = dynamic_cast<MessageView*>(ItemAt(index));
			if (item == NULL)
				break;
			// Forward to MainWindow with message identity
			BMessage fwd(MSG_DELETE_MESSAGE);
			fwd.AddUInt32("timestamp", item->Timestamp());
			fwd.AddString("text", item->Text());
			fwd.AddInt32("index", index);
			Window()->PostMessage(&fwd);
			break;
		}

		case kMsgCopyText:
		{
			int32 index;
			if (message->FindInt32("index", &index) != B_OK)
				break;

			MessageView* item = dynamic_cast<MessageView*>(ItemAt(index));
			if (item == NULL)
				break;

			const char* text = item->Text();
			if (text == NULL || text[0] == '\0')
				break;

			if (be_clipboard->Lock()) {
				be_clipboard->Clear();
				BMessage* clip = be_clipboard->Data();
				clip->AddData("text/plain", B_MIME_TYPE, text, strlen(text));
				be_clipboard->Commit();
				be_clipboard->Unlock();
			}
			break;
		}

		case B_SIMPLE_DATA:
		{
			// Drag-and-drop: check for image files and forward to MainWindow
			entry_ref ref;
			if (message->FindRef("refs", &ref) != B_OK)
				break;
			BNode node(&ref);
			if (node.InitCheck() != B_OK)
				break;
			BNodeInfo info(&node);
			char mimeType[B_MIME_TYPE_LENGTH];
			if (info.GetType(mimeType) == B_OK
				&& strncmp(mimeType, "image/", 6) == 0) {
				BMessage fwd(MSG_IMAGE_SELECTED);
				fwd.AddRef("refs", &ref);
				Window()->PostMessage(&fwd);
			}
			break;
		}

		default:
			BListView::MessageReceived(message);
			break;
	}
}


void
ChatView::AddMessage(const ChatMessage& message, const char* senderName)
{
	// Store message in history
	ChatMessage* stored = new ChatMessage(message);
	fCurrentMessages.AddItem(stored);

	// Create and add visual item
	MessageView* item = new MessageView(message, senderName);

	// Detect @[selfName] mention in incoming messages
	if (!message.isOutgoing && fSelfName.Length() > 0) {
		BString mention;
		mention.SetToFormat("@[%s]", fSelfName.String());
		if (BString(message.text).IFindFirst(mention) >= 0)
			item->SetMention(true);
	}

	// Load saved image from DB if this is an IE2 message
	if (item->IsImageMessage())
		_LoadCachedImage(item);

	// Load cached GIF or trigger download
	if (item->IsGifMessage())
		_LoadCachedGif(item);

	AddItem(item);

	// Trigger download for GIF messages not found in cache
	if (item->IsGifMessage() && item->GifLoadState() == 0
		&& Window() != NULL) {
		item->SetGifLoadState(1);
		BMessage dlMsg(MSG_GIF_DOWNLOAD_REQ);
		dlMsg.AddString("gif_id", item->GifId());
		dlMsg.AddInt32("item_index", CountItems() - 1);
		Window()->PostMessage(&dlMsg);
	}

	// Start GIF animation timer if frames were loaded from cache
	if (item->IsGifMessage() && item->GifFrameCount() > 1)
		StartGifAnimation();

	// Request emoji downloads for any emoji in the message text
	if (!item->IsGifMessage() && !item->IsImageMessage())
		EmojiRenderer::RequestEmoji(message.text, this);

	ScrollToBottom();
}


void
ChatView::PrependMessage(const ChatMessage& message, const char* senderName)
{
	MessageView* item = new MessageView(message, senderName);

	if (item->IsImageMessage())
		_LoadCachedImage(item);
	if (item->IsGifMessage())
		_LoadCachedGif(item);

	AddItem(item, 0);  // Insert at top
}


void
ChatView::SetSelfName(const char* name)
{
	fSelfName = (name != NULL) ? name : "";
}


void
ChatView::UpdateDeliveryStatus(int32 index, uint8 status, uint32 rtt,
	uint8 retryCount)
{
	if (index < 0 || index >= CountItems())
		return;

	MessageView* item = dynamic_cast<MessageView*>(ItemAt(index));
	if (item == NULL)
		return;

	item->SetDeliveryStatus(status, rtt, retryCount);
	InvalidateItem(index);
}


void
ChatView::InvalidateMessage(int32 index)
{
	if (index >= 0 && index < CountItems())
		InvalidateItem(index);
}


void
ChatView::UpdateReactions(int32 index, const char* reactions)
{
	if (index < 0 || index >= CountItems())
		return;

	MessageView* item = dynamic_cast<MessageView*>(ItemAt(index));
	if (item != NULL) {
		item->SetReactions(reactions);
		InvalidateItem(index);
	}
}


void
ChatView::ClearMessages()
{
	// Stop GIF animation
	delete fGifAnimateRunner;
	fGifAnimateRunner = NULL;

	// Remove visual items
	for (int32 i = CountItems() - 1; i >= 0; i--) {
		MessageView* item = dynamic_cast<MessageView*>(RemoveItem(i));
		delete item;
	}

	// Clear stored messages
	fCurrentMessages.MakeEmpty();
}


void
ChatView::SetCurrentContact(ContactInfo* contact)
{
	fCurrentContact = contact;
	fLoadedOffset = 0;
	fHasOlderMessages = false;
	if (contact != NULL)
		fCurrentContactName = contact->name;
	else
		fCurrentContactName = "";

	// Clear current view and load contact's message history
	ClearMessages();

	if (contact != NULL) {
		int32 totalMessages = contact->messages.CountItems();
		int32 startIdx = (totalMessages > kMessagePageSize)
			? (totalMessages - kMessagePageSize) : 0;
		fLoadedOffset = startIdx;
		fHasOlderMessages = (startIdx > 0);

		for (int32 i = startIdx; i < totalMessages; i++) {
			ChatMessage* msg = contact->messages.ItemAt(i);
			if (msg != NULL) {
				_AddMessageItem(*msg, _SenderNameOf(*msg).String());
			}
		}
		ScrollToBottom();

		// Start GIF animation if any loaded GIFs have multiple frames
		for (int32 i = 0; i < CountItems(); i++) {
			MessageView* mv = dynamic_cast<MessageView*>(ItemAt(i));
			if (mv != NULL && mv->IsGifMessage()
				&& mv->GifFrameCount() > 1) {
				StartGifAnimation();
				break;
			}
		}
	}
}


void
ChatView::LoadOlderMessages()
{
	if (fCurrentContact == NULL || !fHasOlderMessages)
		return;

	int32 endIdx = fLoadedOffset;
	int32 startIdx = (endIdx > kMessagePageSize)
		? (endIdx - kMessagePageSize) : 0;
	fLoadedOffset = startIdx;
	fHasOlderMessages = (startIdx > 0);

	// Prepend older messages (oldest first = insert at top)
	int32 inserted = 0;
	for (int32 i = startIdx; i < endIdx; i++) {
		ChatMessage* msg = fCurrentContact->messages.ItemAt(i);
		if (msg != NULL) {
			_AddMessageItem(*msg, _SenderNameOf(*msg).String(), inserted);
			inserted++;
		}
	}

	// Keep scroll position stable (offset by inserted items)
	if (inserted > 0) {
		BFont font;
		GetFont(&font);
		float totalHeight = 0;
		for (int32 i = 0; i < inserted; i++) {
			BListItem* item = ItemAt(i);
			if (item != NULL)
				totalHeight += item->Height() + 1;
		}
		ScrollBy(0, totalHeight);
	}
}


BString
ChatView::_SenderNameOf(const ChatMessage& message) const
{
	if (message.isOutgoing)
		return "Me";
	if (message.txtType == TXT_TYPE_SIGNED_PLAIN && fContactManager != NULL)
		return fContactManager->PostAuthorName(message.pubKeyPrefix);
	return fCurrentContactName;
}


// Shared helper for creating and adding a MessageView
void
ChatView::_AddMessageItem(const ChatMessage& msg, const char* senderName,
	int32 insertAt)
{
	MessageView* item = new MessageView(msg, senderName);

	// Detect @[selfName] mention
	if (!msg.isOutgoing && fSelfName.Length() > 0) {
		BString mention;
		mention.SetToFormat("@[%s]", fSelfName.String());
		if (BString(msg.text).IFindFirst(mention) >= 0)
			item->SetMention(true);
	}

	if (item->IsImageMessage())
		_LoadCachedImage(item);
	if (item->IsGifMessage())
		_LoadCachedGif(item);

	if (insertAt >= 0)
		AddItem(item, insertAt);
	else
		AddItem(item);

	// Trigger GIF download if not cached
	if (item->IsGifMessage() && item->GifLoadState() == 0
		&& Window() != NULL) {
		item->SetGifLoadState(1);
		BMessage dlMsg(MSG_GIF_DOWNLOAD_REQ);
		dlMsg.AddString("gif_id", item->GifId());
		dlMsg.AddInt32("item_index", IndexOf(item));
		Window()->PostMessage(&dlMsg);
	}

	if (!item->IsGifMessage() && !item->IsImageMessage())
		EmojiRenderer::RequestEmoji(msg.text, this);
}


OwningObjectList<ChatMessage>*
ChatView::GetMessageHistory()
{
	return &fCurrentMessages;
}


void
ChatView::StartGifAnimation()
{
	if (fGifAnimateRunner != NULL)
		return;

	BMessage msg(MSG_GIF_ANIMATE);
	fGifAnimateRunner = new BMessageRunner(BMessenger(this), &msg,
		50000);  // 50ms = 20fps
}


void
ChatView::ScrollToBottom()
{
	if (CountItems() == 0)
		return;

	int32 lastIndex = CountItems() - 1;
	Select(lastIndex);
	ScrollToSelection();
	Deselect(lastIndex);
}


void
ChatView::_LoadCachedImage(MessageView* item)
{
	uint8* jpegData = NULL;
	size_t jpegSize = 0;
	int32 w = 0, h = 0;
	if (DatabaseManager::Instance()->LoadImage(
		item->ImageSessionId(), &jpegData, &jpegSize, &w, &h)) {
		BBitmap* bitmap = ImageCodec::DecompressImageData(jpegData, jpegSize);
		if (bitmap != NULL)
			item->SetImageBitmap(bitmap);
		free(jpegData);
	}
}


void
ChatView::_LoadCachedGif(MessageView* item)
{
	BString cachePath;
	cachePath.SetToFormat(
		"/boot/home/config/settings/Sestriere/gif_cache/%s.gif",
		item->GifId());
	BEntry entry(cachePath.String());
	if (!entry.Exists())
		return;

	off_t fileSize;
	entry.GetSize(&fileSize);
	if (fileSize <= 0)
		return;

	uint8* gifData = static_cast<uint8*>(malloc(fileSize));
	if (gifData == NULL)
		return;

	BFile file(cachePath.String(), B_READ_ONLY);
	if (file.Read(gifData, fileSize) == fileSize) {
		BBitmap** frames = NULL;
		uint32* durations = NULL;
		int32 frameCount = 0;
		if (ImageCodec::DecompressGifFrames(gifData, fileSize,
			&frames, &durations, &frameCount) == B_OK) {
			item->SetGifFrames(frames, durations, frameCount);
		}
	}
	free(gifData);
}
