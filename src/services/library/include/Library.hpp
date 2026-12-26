/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <functional>
#include <optional>

#include <QAbstractListModel>
#include <QDateTime>
#include <QFuture>
#include <QList>
#include <QSet>

#include "ApiTypes.hpp"
#include "Connection.hpp"

namespace photobook::library
{

// Loads at login, empties at logout. A library made for albums shows one album at a time, and nothing until
// openAlbum().
class Library : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(QString searchText READ searchText NOTIFY searchChanged)
    Q_PROPERTY(QString albumName READ albumName NOTIFY searchChanged)  // album content only
    Q_PROPERTY(Order order READ order WRITE setOrder NOTIFY searchChanged)
    Q_PROPERTY(Grouping grouping READ grouping WRITE setGrouping NOTIFY groupingChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool selecting READ isSelecting NOTIFY selectingChanged)
    Q_PROPERTY(bool deleting READ isDeleting NOTIFY deletingChanged)  // waiting for the server
    Q_PROPERTY(bool linking READ isLinking NOTIFY linkingChanged)     // waiting for the server
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
    Q_PROPERTY(bool tooManySelected READ tooManySelected NOTIFY selectionChanged)  // to change at once
    Q_PROPERTY(int maximumChangedItems READ maximumChangedItems CONSTANT)
    Q_PROPERTY(bool changingAlbum READ isChangingAlbum NOTIFY changingAlbumChanged)  // waiting for the server
    Q_PROPERTY(int movingMediaId READ movingMediaId NOTIFY movingChanged)            // the dragged item; -1 when none
    Q_PROPERTY(int movingCount READ movingCount NOTIFY movingChanged)                // it and those moved with it
    // Over the media loaded so far, e.g. an album's details once allLoaded
    Q_PROPERTY(bool allLoaded READ allLoaded NOTIFY allLoadedChanged)
    Q_PROPERTY(int imageCount READ imageCount NOTIFY countChanged)
    Q_PROPERTY(int videoCount READ videoCount NOTIFY countChanged)
    Q_PROPERTY(QDateTime firstTakenAt READ firstTakenAt NOTIFY countChanged)  // invalid without media
    Q_PROPERTY(QDateTime lastTakenAt READ lastTakenAt NOTIFY countChanged)

public:
    enum class Order
    {
        NewestFirst,  // by the date the photo was taken
        OldestFirst,
        RecentlyAdded,  // by the date it came into the library
        Random,
    };
    Q_ENUM(Order)

    // As the tabs keep a sort: a word such as "oldest_first"; an unknown word or none is the first order.
    static Order orderFromWord(const QString& word);
    static QString wordOf(Order order);

    // By the sort's date: the date taken, or the date added for Recently added. None while random.
    enum class Grouping
    {
        None,
        Year,
        Month,
    };
    Q_ENUM(Grouping)

    // As the tabs keep a group: "year" or "month"; empty for none, and an unknown word is none.
    static Grouping groupingFromWord(const QString& word);
    static QString wordOf(Grouping grouping);

    enum Role
    {
        FileNameRole = Qt::UserRole + 1,
        ThumbnailUrlRole,       // the small thumbnail; loading it needs the login token
        LargeThumbnailUrlRole,  // for large tiles, where the small one would look blurry
        TakenAtRole,
        WidthRole,
        HeightRole,
        SelectedRole,
        IsVideoRole,
        DurationTextRole,  // a video's length, e.g. "3:42"; empty for an image
        VariantCountRole,  // those the user sees, itself included; 0: no other
        GroupRole,         // the heading of its group, e.g. "2024" or "March 2024"; empty when not grouped
    };

    enum class Content
    {
        Search,
        Album,
    };

    static constexpr int pageSize = 100;

    explicit Library(connection::Connection* connection, Content content = Content::Search, QObject* parent = nullptr);

    // The album's media in its own order, all of them, as it was opened on purpose: no tab's rules apply.
    // The name is without "album:". An album without media (its tag removed since it was listed) is an error.
    void openAlbum(const QString& albumName);
    QString albumName() const;

    // The server's search syntax; empty: all media. Inside the library tab's rules.
    Q_INVOKABLE void search(const QString& text);
    // The current library tab: its filter, in the search syntax and searched together with the user's text, after it;
    // the text searched in it; its sort. Searches once if any of them changes. Not for album content.
    void showTab(const QString& query, const QString& text, Order order);
    Q_INVOKABLE void reload();
    // Does nothing if all is loaded or a page is on its way.
    Q_INVOKABLE void loadMore();

    QString searchText() const;
    Order order() const;
    void setOrder(Order order);
    Grouping grouping() const;
    void setGrouping(Grouping grouping);  // no new search: only the headings change
    bool isLoading() const;
    QString errorMessage() const;
    int count() const;       // loaded so far
    int totalCount() const;  // over all pages; -1 until the server has said, or if it could not
    bool hasMoreToLoad() const;
    std::optional<server_client::Media> mediaAt(int row) const;  // nothing for a row that is not there
    // Matched by id, e.g. after its tags changed on the server.
    void replaceMedia(const server_client::Media& media);

    // Selecting media for changing their tags at once. There is a selection only while selecting: selecting an
    // item starts it, stopping empties the selection, and so does logging out. The selection is kept by id,
    // so it stays while pages load; a new search empties it and goes on selecting.
    Q_INVOKABLE void startSelecting();
    Q_INVOKABLE void stopSelecting();
    bool isSelecting() const;
    Q_INVOKABLE void toggleSelected(int row);  // also where a range starts
    // Shift+click: from where the last range started to this row
    Q_INVOKABLE void selectRange(int row, bool addToSelection);
    Q_INVOKABLE void clearSelection();
    QList<server_client::Media> selectedMedia() const;  // in the order of the results
    Q_INVOKABLE int mediaIdAt(int row) const;           // -1 for a row that is not there
    // What an action from a tile's menu acts on: the selection if there is one, else the tile's own item.
    QList<server_client::Media> chosenMedia(int row) const;
    // How many of those are videos, e.g. for showing Download
    Q_INVOKABLE int chosenVideoCount(int row) const;
    Q_INVOKABLE int chosenCount(int row) const;  // e.g. for the question before deleting them

    // On the server (it needs the user's delete permission): the chosen media, or one item, e.g. the viewer's, which
    // need not be in this list.
    // Once the server has deleted them, their rows go, or show the next variant; mediaDeleted() then tells the app, for
    // its other lists.
    Q_INVOKABLE void deleteChosenMedia(int row);
    void deleteItem(const server_client::Media& media);
    bool isDeleting() const;
    int selectedCount() const;
    bool tooManySelected() const;
    int maximumChangedItems() const;
    // The same for media deleted from another list, as its mediaDeleted() gives them
    void takeDeleted(const QList<int>& mediaIds, const QList<QList<int>>& variants);
    // The selected media become variants of each other, the first of them in this list the first; others they already
    // had come along. The selection is empty then. regrouped() is as Variants::regrouped().
    Q_INVOKABLE void linkSelected();
    bool isLinking() const;
    // Rows only; the last ones first, so a viewer stepping through follows.
    void removeMedia(const QList<int>& mediaIds);
    // After variants changed (Variants::regrouped()): what this list shows of mediaIds now takes the place of what it
    // showed, one beside the other. Nothing for a list that shows none of them; variantsPlaced() once it is done.
    QFuture<void> placeVariants(const QList<int>& mediaIds, const QList<int>& askWith);
    int rowOf(int mediaId) const;  // -1 if it is not in the list

    // An album's own order (album content only), changed by dragging the item at row, or the selection if that item
    // is in it. While moving, the dragged item stands in the list for the place where they will land, and the others
    // leave the list. previewMove() moves that place to toRow; finishMove() puts them there in their order and tells
    // the server, going back if it refuses; cancelMove() puts everything back. Put at the end of an album not loaded
    // to its end, they leave the list until their page comes. startMove() gives false if they cannot be moved now;
    // albumChangeFailed() says so if they are too many.
    Q_INVOKABLE bool startMove(int row);
    Q_INVOKABLE void previewMove(int toRow);
    Q_INVOKABLE void finishMove();
    Q_INVOKABLE void cancelMove();
    int movingMediaId() const;
    int movingCount() const;
    // Of the moving items, the dragged one first
    Q_INVOKABLE QList<QUrl> movingThumbnailUrls(int most) const;
    // The chosen media leave the album; removedFromAlbum() gives them as they are then.
    Q_INVOKABLE void removeChosenFromAlbum(int row);
    bool isChangingAlbum() const;
    bool allLoaded() const;
    int imageCount() const;
    int videoCount() const;
    QDateTime firstTakenAt() const;
    QDateTime lastTakenAt() const;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    bool canFetchMore(const QModelIndex& parent) const override;
    void fetchMore(const QModelIndex& parent) override;

Q_SIGNALS:
    void searchChanged();
    void groupingChanged();
    void loadingChanged();
    void errorMessageChanged();
    void countChanged();
    void allLoadedChanged();
    void totalCountChanged();
    void selectionChanged();
    void selectingChanged();
    void deletingChanged();
    // variants: of each deleted item that had others, all of them, itself included
    void mediaDeleted(const QList<int>& mediaIds, const QList<QList<int>>& variants);
    void linkingChanged();
    void regrouped(const QList<int>& mediaIds, const QList<int>& askWith);
    void linkFailed(const QString& message);
    void variantsPlaced();
    void deleteFailed(const QString& message);
    void changingAlbumChanged();
    void movingChanged();
    void removedFromAlbum(const QList<server_client::Media>& media);
    void albumChangeFailed(const QString& message);

private:
    void loadPage(const QString& cursor);
    void setTotalCount(int totalCount);
    void setAllLoaded(bool allLoaded);
    void setSelection(const QSet<int>& mediaIds);
    void setSelecting(bool selecting);
    void deleteMedia(const QList<server_client::Media>& media);
    void deleteNow(const QList<int>& mediaIds, const QList<QList<int>>& variants);
    void
    dropDeleted(const QList<int>& mediaIds, const QList<QList<int>>& variants, const std::function<void()>& finished);
    void setDeleting(bool deleting);
    void setLinking(bool linking);
    void setChangingAlbum(bool changing);
    void moveRowTo(int from, int to);
    void insertRows(int row, const QList<server_client::Media>& media);
    void stopMoving();
    void restoreOrder(const QList<server_client::Media>& media);
    void replaceRows(const QList<int>& mediaIds, const QList<server_client::Media>& shown);
    void addPage(const server_client::MediaPage& page);
    void clearMedia();
    void setLoading(bool loading);
    void setErrorMessage(const QString& message);
    server_client::MediaQuery queryFor(const QString& cursor) const;
    QString groupOf(const server_client::Media& media) const;

    connection::Connection* m_connection;
    Content m_content;
    QString m_albumName;  // none yet: nothing to show
    QList<server_client::Media> m_media;
    QString m_searchText;
    QString m_tabQuery;
    Order m_order = Order::NewestFirst;
    Grouping m_grouping = Grouping::None;
    qint64 m_randomSeed = 0;  // a random order stays the same while paging
    QString m_nextCursor;
    bool m_allLoaded = true;  // no more pages to load
    bool m_loading = false;
    int m_searchNumber = 0;  // answers to an older search are ignored
    QString m_errorMessage;
    int m_totalCount = -1;
    QSet<int> m_selectedMediaIds;
    int m_rangeStartRow = -1;  // none yet
    bool m_selecting = false;
    bool m_deleting = false;
    bool m_linking = false;
    bool m_changingAlbum = false;
    QList<server_client::Media> m_moveStart;  // the list as it was before moving
    QList<server_client::Media> m_moving;     // in the list's order
    int m_movingMediaId = -1;
};

}  // namespace photobook::library
