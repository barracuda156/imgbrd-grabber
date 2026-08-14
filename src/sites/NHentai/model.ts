const THUMBNAILS_DOMAIN = "t4.nhentai.net";
const IMAGES_DOMAIN = "i4.nhentai.net";

// API v2 and the CDN address content by relative path, e.g. "galleries/<media_id>/1.webp"
function imageUrl(path: string): string {
    return "https://" + IMAGES_DOMAIN + "/" + path;
}
function thumbnailUrl(path: string): string {
    return "https://" + THUMBNAILS_DOMAIN + "/" + path;
}

function makeSearchGallery(gallery: any): IImage {
    return {
        type: "gallery",
        id: gallery["id"],
        name: gallery["english_title"] ? gallery["english_title"] : gallery["japanese_title"],
        gallery_count: gallery["num_pages"],
        tags: gallery["tag_ids"].map((id: number) => ({ id })),
        preview_url: thumbnailUrl(gallery["thumbnail"]),
        preview_width: gallery["thumbnail_width"],
        preview_height: gallery["thumbnail_height"],
    };
}

function makeGallery(gallery: any): IImage {
    gallery.type = "gallery";
    return gallery;
}

function makeImage(image: any): IImage {
    image["file_url"] = image["preview_url"]
        .replace(/https:\/\/t([\d]?)\./, "https://i$1.")
        .replace(/t\.(jpg|png|gif|webp)(\.webp)?$/, ".$1");
    return image;
}

const tagTypeMap: Record<string, string> = {
    tag: "general",
    language: "meta",
    category: "general",
    character: "character",
    parody: "copyright",
    artist: "artist",
    group: "artist",
};

function makeTag(tag: any): ITag {
    return {
        id: tag["id"],
        type: tag["type"] in tagTypeMap ? tagTypeMap[tag["type"]] : undefined,
        name: tag["name"],
        count: tag["count"],
    };
}

const meta: Record<string, MetaField> = {
    sort: {
        type: "options",
        "default": "date",
        options: ["popular", "popular-today", "popular-week", "popular-month", "date"],
    }
};
export const source: ISource = {
    name: "NHentai",
    modifiers: ["parodies:", "tag:"],
    forcedTokens: ["*"],
    searchFormat: {
        and: " ",
    },
    meta,
    apis: {
        json: {
            name: "JSON",
            auth: [],
            forcedLimit: 25,
            search: {
                url: (query: ISearchQuery): string => {
                    const search = Grabber.parseSearchQuery(query.search, meta);
                    if (search.query.length > 0) {
                        return "/api/v2/search?page=" + query.page + "&sort=" + search.sort + "&query=" + encodeURIComponent(search.query);
                    }
                    if (search.sort !== "date") {
                        console.warn("Sorting is not supported without search.");
                    }
                    return "/api/v2/galleries?page=" + query.page;
                },
                parse: (src: string): IParsedSearch => {
                    const data = JSON.parse(src);
                    return {
                        images: data["result"].map(makeSearchGallery),
                        pageCount: data["num_pages"],
                        imageCount: data["total"],
                    };
                },
            },
            gallery: {
                url: (query: IGalleryQuery): string => {
                    return "/api/v2/galleries/" + query.id;
                },
                parse: (src: string): IParsedGallery => {
                    const data = JSON.parse(src);
                    const tags = data["tags"].map(makeTag);

                    const images: IImage[] = data["pages"].map((page: any) => ({
                        created_at: data["upload_date"],
                        tags,
                        file_url: imageUrl(page["path"]),
                        width: page["width"],
                        height: page["height"],
                        preview_url: thumbnailUrl(page["thumbnail"]),
                    }));

                    return {
                        images,
                        pageCount: 1,
                        imageCount: data["num_pages"],
                    };
                },
            },
        },
        html: {
            name: "Regex",
            auth: [],
            forcedLimit: 25,
            search: {
                url: (query: ISearchQuery): string => {
                    const search = Grabber.parseSearchQuery(query.search, meta);
                    if (search.query.length > 0) {
                        return "/search?page=" + query.page + "&sort=" + search.sort + "&q=" + encodeURIComponent(search.query);
                    }
                    if (search.sort !== "date") {
                        console.warn("Sorting is not supported without search.");
                    }
                    return "/?page=" + query.page;
                },
                parse: (src: string): IParsedSearch => {
                    const matches = Grabber.regexMatches('<div class="gallery[^"]*"><a href="(?<page_url>/g/(?<id>[0-9]+)/)" class="cover"[^>]*>(?:<!---->)?<img[^>]*src="(?<preview_url>[^"]+)"[^>]*>(?:<!---->)?\\s*<div class="caption">(?<name>[^<]+)</div>', src);
                    const images = matches.map(makeGallery);
                    return {
                        images,
                        pageCount: Grabber.regexToConst("page", '<a href="[^"]+page=(?<page>[0-9]+)[^"]*" class="last[^"]*"', src),
                    };
                },
            },
            gallery: {
                url: (query: IGalleryQuery): string => {
                    return "/g/" + query.id + "/";
                },
                parse: (src: string): IParsedGallery => {
                    const matches = Grabber.regexMatches('<a class="gallerythumb[^"]*"[^>]*>(?:<!---->)?<img[^>]*width="(?<preview_width>[0-9]+)" height="(?<preview_height>[0-9]+)"[^>]*src="(?<preview_url>[^"]+)"', src);
                    const images = matches.map(makeImage);
                    return {
                        images,
                        pageCount: 1,
                        imageCount: images.length,
                    };
                },
            },
        },
    },
};
