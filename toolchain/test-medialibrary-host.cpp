// SPDX-License-Identifier: MIT
#include <medialibrary/IMediaLibrary.h>
#include <medialibrary/IMedia.h>
#include <medialibrary/IPlaylist.h>
#include <medialibrary/IQuery.h>
#include <atomic>
#include <cassert>
#include <chrono>
#include <iostream>
#include <memory>
#include <thread>
using namespace medialibrary;
struct Callback final: IMediaLibraryCb {
    std::atomic<int> thumbnail{0};
    std::atomic<bool> failed{false};
void onMediaAdded( std::vector<MediaPtr> media ) override {}
void onMediaModified( std::set<int64_t> mediaIds ) override {}
void onMediaDeleted( std::set<int64_t> mediaIds ) override {}
void onArtistsAdded( std::vector<ArtistPtr> artists ) override {}
void onArtistsModified( std::set<int64_t> artistsIds ) override {}
void onArtistsDeleted( std::set<int64_t> artistsIds ) override {}
void onAlbumsAdded( std::vector<AlbumPtr> albums ) override {}
void onAlbumsModified( std::set<int64_t> albumsIds ) override {}
void onAlbumsDeleted( std::set<int64_t> albumsIds ) override {}
void onPlaylistsAdded( std::vector<PlaylistPtr> playlists ) override {}
void onPlaylistsModified( std::set<int64_t> playlistsIds ) override {}
void onPlaylistsDeleted( std::set<int64_t> playlistIds ) override {}
void onGenresAdded( std::vector<GenrePtr> genres ) override {}
void onGenresModified( std::set<int64_t> genresIds ) override {}
void onGenresDeleted( std::set<int64_t> genreIds ) override {}
void onMediaGroupsAdded( std::vector<MediaGroupPtr> mediaGroups ) override {}
void onMediaGroupsModified( std::set<int64_t> mediaGroupsIds ) override {}
void onMediaGroupsDeleted( std::set<int64_t> mediaGroupsIds ) override {}
void onBookmarksAdded( std::vector<BookmarkPtr> bookmarks ) override {}
void onBookmarksModified( std::set<int64_t> bookmarkIds ) override {}
void onBookmarksDeleted( std::set<int64_t> bookmarkIds ) override {}
void onFoldersAdded( std::vector<FolderPtr> folders ) override {}
void onFoldersModified( std::set<int64_t> folderIds ) override {}
void onFoldersDeleted( std::set<int64_t> folderIds ) override {}
void onSubscriptionsAdded( std::vector<SubscriptionPtr> subscriptions ) override {}
void onSubscriptionsModified( std::set<int64_t> subscriptionIds ) override {}
void onSubscriptionsDeleted( std::set<int64_t> subscriptionsIds ) override {}
void onDiscoveryStarted() override {}
void onDiscoveryProgress( const std::string& currentFolder ) override {}
void onDiscoveryCompleted() override {}
void onDiscoveryFailed( const std::string& root ) override {failed.store(true);}
void onRootAdded( const std::string& root, bool success ) override {}
void onRootRemoved( const std::string& root, bool success ) override {}
void onRootBanned( const std::string& root, bool success ) override {}
void onRootUnbanned( const std::string& root, bool success ) override {}
void onParsingStatsUpdated( uint32_t opsDone, uint32_t opsScheduled ) override {}
void onBackgroundTasksIdleChanged( bool isIdle ) override {}
void onMediaThumbnailReady( MediaPtr media, ThumbnailSizeType sizeType, bool success ) override {thumbnail.store(success ? 1 : -1);}
void onHistoryChanged( HistoryType type ) override {}
void onRescanStarted() override {}
void onSubscriptionNewMedia( std::set<int64_t> subscriptionId ) override {}
void onSubscriptionCacheUpdated( int64_t subscriptionId ) override {}
void onCacheIdleChanged( bool idle ) override {}
};
int main(int argc,char** argv) {
    assert(argc==2);
    const std::string base=argv[1], db=base+"/media.db", cache=base+"/cache";
    const std::string root="file://"+base+"/media";
    int64_t mediaId=0, listId=0;
    Callback cb;
    {
        std::unique_ptr<IMediaLibrary> ml(NewMediaLibrary(db.c_str(),cache.c_str(),true,nullptr));
        assert(ml && ml->initialize(&cb)==InitializeResult::Success);
        ml->discover(root);
        auto end=std::chrono::steady_clock::now()+std::chrono::seconds(40);
        MediaPtr vid;
        while (std::chrono::steady_clock::now()<end && !cb.failed) {
            if (ml->videoFiles()->count()==2) {
                auto p=ml->videoFiles()->items(1,0);
                if (p.size()==1 && p[0]->duration()>0) {vid=p[0];break;}
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        assert(vid && ml->videoFiles()->items(1,1).size()==1);
        assert(ml->videoFiles()->items(1,0)[0]->id()!=ml->videoFiles()->items(1,1)[0]->id());
        mediaId=vid->id();
        std::cout<<"DISCOVERY count=2 paginated; duration="<<vid->duration()<<std::endl;
        assert(vid->setLastTime(vid->duration()/2)==IMedia::ProgressResult::AsIs);
        assert(vid->lastTime()==vid->duration()/2);
        auto hist=ml->history(HistoryType::Local);
        assert(hist->count()==1 && hist->items(100,0)[0]->id()==mediaId);
        auto pl=ml->createPlaylist("Witness");
        assert(pl);
        listId=pl->id();
        assert(pl->append(std::vector<int64_t>(501,mediaId)));
        assert(pl->nbMedia()==501);
        assert(pl->media(nullptr)->items(500,0).size()==500);
        assert(pl->media(nullptr)->items(500,500).size()==1);
        std::cout<<"PLAYLIST 501 items, two pages; progress and history persisted"<<std::endl;
        assert(vid->requestThumbnail(ThumbnailSizeType::Thumbnail,480,0,0.4f));
        end=std::chrono::steady_clock::now()+std::chrono::seconds(30);
        while (!cb.thumbnail && std::chrono::steady_clock::now()<end)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        assert(cb.thumbnail==1);
        auto thumbnail=ml->media(mediaId)->thumbnailMrl(ThumbnailSizeType::Thumbnail);
        assert(!thumbnail.empty());
        std::cout<<"THUMBNAIL "<<thumbnail<<std::endl;
    }
    {
        std::unique_ptr<IMediaLibrary> ml(NewMediaLibrary(db.c_str(),cache.c_str(),true,nullptr));
        assert(ml && ml->initialize(&cb)==InitializeResult::Success);
        auto m=ml->media(mediaId);
        assert(m && m->lastTime()==m->duration()/2);
        assert(m->thumbnailStatus(ThumbnailSizeType::Thumbnail)==ThumbnailStatus::Available);
        assert(ml->playlist(listId)->nbMedia()==501);
        std::cout<<"REOPEN id, progress, JPEG and 501 entries retained"<<std::endl;
    }
}
