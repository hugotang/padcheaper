#pragma once
#import <UIKit/UIKit.h>

static inline UIColor *PHUIColorMint(void) {
    return [UIColor colorWithRed:0.486 green:0.890 blue:0.702 alpha:1.0];
}

static inline UIColor *PHUIColorGold(void) {
    return [UIColor colorWithRed:0.941 green:0.812 blue:0.525 alpha:1.0];
}

static inline UIColor *PHUIColorDeepInk(void) {
    return [UIColor colorWithRed:0.047 green:0.082 blue:0.102 alpha:1.0];
}

static inline UIColor *PHUIColorSurfaceBase(void) {
    return [UIColor colorWithRed:0.067 green:0.106 blue:0.133 alpha:1.0];
}

static inline UIColor *PHUIColorSurfaceElevated(void) {
    return [UIColor colorWithRed:0.094 green:0.149 blue:0.188 alpha:1.0];
}

static inline UIColor *PHUIColorBorderSubtle(void) {
    return [UIColor colorWithRed:0.686 green:0.776 blue:0.824 alpha:0.16];
}

// Shared presentation only; editors still own their drafts and save callbacks.
static inline void PHOrbStyleButton(UIButton *button, NSString *title, BOOL primary) {
    UIButtonConfiguration *config = primary ? [UIButtonConfiguration filledButtonConfiguration] :
        [UIButtonConfiguration tintedButtonConfiguration];
    config.title = title;
    config.cornerStyle = UIButtonConfigurationCornerStyleLarge;
    if (primary) {
        config.baseBackgroundColor = PHUIColorMint();
        config.baseForegroundColor = PHUIColorDeepInk();
    } else {
        config.baseBackgroundColor = [UIColor colorWithWhite:1.0 alpha:0.07];
        config.baseForegroundColor = PHUIColorMint();
    }
    config.contentInsets = NSDirectionalEdgeInsetsMake(10, 14, 10, 14);
    button.configuration = config;
    button.tintColor = PHUIColorMint();
    button.titleLabel.numberOfLines = 0;
    button.titleLabel.lineBreakMode = NSLineBreakByWordWrapping;
    button.contentHorizontalAlignment = primary ? UIControlContentHorizontalAlignmentCenter : UIControlContentHorizontalAlignmentLeading;
}

static inline void PHOrbStyleHeader(UIStackView *header, UILabel *title, UIButton *cancel) {
    header.alignment = UIStackViewAlignmentCenter;
    [title setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    [cancel setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [cancel setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
}

static inline UIStackView *PHOrbSwitchRow(UIView *text, UISwitch *toggle) {
    [text setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    [toggle setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [toggle setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    toggle.onTintColor = PHUIColorMint();
    UIStackView *row = [[UIStackView alloc] initWithArrangedSubviews:@[text, toggle]];
    row.alignment = UIStackViewAlignmentCenter; row.spacing = 12;
    [row.heightAnchor constraintGreaterThanOrEqualToConstant:44].active = YES;
    return row;
}

static inline UIStackView *PHOrbEditorSection(NSString *title, UIStackView *content, BOOL collapsible, NSString *identifier) {
    content.axis = UILayoutConstraintAxisVertical; content.spacing = 10;
    UIStackView *card = [UIStackView new]; card.axis = UILayoutConstraintAxisVertical; card.spacing = 12;
    card.backgroundColor = PHUIColorSurfaceElevated();
    card.layer.cornerRadius = 16;
    card.layer.cornerCurve = kCACornerCurveContinuous;
    card.layer.borderWidth = 1;
    card.layer.borderColor = PHUIColorBorderSubtle().CGColor;
    card.layoutMargins = UIEdgeInsetsMake(14, 14, 14, 14); card.layoutMarginsRelativeArrangement = YES;
    if (collapsible) {
        UIButton *disclosure = [UIButton buttonWithType:UIButtonTypeSystem];
        UIButtonConfiguration *config = [UIButtonConfiguration plainButtonConfiguration];
        config.title = title;
        config.baseForegroundColor = PHUIColorMint();
        config.contentInsets = NSDirectionalEdgeInsetsMake(8, 2, 8, 2);
        config.image = [UIImage systemImageNamed:@"chevron.down"]; config.imagePlacement = NSDirectionalRectEdgeTrailing;
        config.imagePadding = 8; disclosure.configuration = config;
        disclosure.tintColor = PHUIColorMint();
        disclosure.contentHorizontalAlignment = UIControlContentHorizontalAlignmentFill;
        disclosure.accessibilityIdentifier = identifier;
        disclosure.accessibilityValue = @"已收起";
        [disclosure.heightAnchor constraintGreaterThanOrEqualToConstant:44].active = YES;
        content.hidden = YES;
        __weak UIStackView *weakCard = card; __weak UIButton *weakButton = disclosure;
        [disclosure addAction:[UIAction actionWithHandler:^(__kindof UIAction *action) {
            (void)action;
            UIStackView *body = content; UIButton *button = weakButton; UIStackView *container = weakCard;
            [body endEditing:YES]; body.hidden = !body.hidden;
            // Remove folded stacks instead of forcing their fixed-height text
            // fields to zero through UIStackView's required hiding constraint.
            if (body.hidden) { [container removeArrangedSubview:body]; [body removeFromSuperview]; }
            else [container addArrangedSubview:body];
            UIButtonConfiguration *changed = button.configuration;
            changed.image = [UIImage systemImageNamed:body.hidden ? @"chevron.down" : @"chevron.up"];
            button.configuration = changed; button.accessibilityValue = body.hidden ? @"已收起" : @"已展開";
            UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, button);
        }] forControlEvents:UIControlEventTouchUpInside];
        [card addArrangedSubview:disclosure];
    } else {
        UILabel *label = [UILabel new]; label.text = title; label.numberOfLines = 0;
        label.font = [UIFont systemFontOfSize:12 weight:UIFontWeightSemibold];
        label.textColor = [UIColor colorWithRed:0.64 green:0.75 blue:0.80 alpha:1.0];
        label.accessibilityTraits |= UIAccessibilityTraitHeader;
        [card addArrangedSubview:label];
    }
    if (!collapsible) [card addArrangedSubview:content];
    return card;
}
